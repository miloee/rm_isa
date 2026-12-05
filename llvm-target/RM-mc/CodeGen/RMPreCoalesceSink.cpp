//===- RMPreCoalesceSink.cpp - sink single-use ALU defs toward their copy -*-===//
//
// 寄存器分配前的 coalescing 准备工作。
//
// 问题（Dhrystone strcmp 的内层循环）：
//
//   %7:gpr  = ADDI %21, 1      ; a_next = a + 1
//   %26:gpr = ADDI %26, 1
//   %22:gpr = LBU  0, %21      ; *a   —— 用了 %21 的旧值
//   %21:gpr = COPY %7          ; phi 回边拷贝
//
// %7 定义在 %21 的活跃区间内部，%21 在 ADDI 之后还被 LBU 使用，两条活跃区间
// 重叠，RegisterCoalescer 无法把 %7 coalesce 进 %21，只能留一条 `mv`（每字符
// 多 1 条指令）。把 `%7 = ADDI %21, 1` 沉到 LBU 之后、紧挨 phi 拷贝，两条活跃
// 区间就变成首尾相接，coalescer 合并成 in-place 的 `addi %21, %21, 1`。
//
// 判据（保守，只在能证明等价时动）：
//   * 指令是纯 ALU（白名单，无副作用、非 barrier/terminator/call）；
//   * 唯一的虚拟寄存器定义 D 只有一个非调试使用，且使用者是
//       - 同一基本块里的 COPY（并且 D 是它的源操作数），或
//       - PHI（phi elimination 会把回边拷贝追加到本块末尾）；
//   * 把指令向下移动到目标位置的过程中，跨过的指令不定义它的任何源寄存器
//     （否则会改变语义），也不是 call/barrier/inline asm/terminator/PHI；
//   * 至少跨过一条**使用它源寄存器**的指令——这正是阻止 coalescing 的原因；
//     没有这种指令时本来就能 coalesce，不动。
//
// 只移动纯 ALU、只跨不影响其操作数的指令，因此是机器 SSA 下的安全后移。
// 移动会让源寄存器的活跃区间略微变长（这正是我们要的：让它活过那次读），
// 目标寄存器 D 的区间则变短。移动后清掉相关 kill 标志（LiveVariables 在本
// pass 之后运行，会重算）。
//
//===----------------------------------------------------------------------===//

#include "RMPreCoalesceSink.h"
#include "RM.h"
#include "RMSubtarget.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

namespace {

// 可安全后移的纯 ALU 指令（无访存、无副作用、无隐式定义）。
static bool isSimpleAlu(unsigned Opc) {
  switch (Opc) {
  case RM::ADDI: case RM::ADDIW: case RM::ADD: case RM::ADDW:
  case RM::SUB: case RM::SUBW:
  case RM::AND: case RM::OR: case RM::XOR:
  case RM::ANDI: case RM::ORI: case RM::XORI:
  case RM::SLLI: case RM::SRLI: case RM::SRAI:
  case RM::SLL: case RM::SRL: case RM::SRA:
  case RM::SLLW: case RM::SRLW: case RM::SRAW:
  case RM::MUL: case RM::MULW:
  case RM::SLT: case RM::SLTU: case RM::SLTI: case RM::SLTIU:
  case RM::SEQZ: case RM::SNEZ:
  case RM::ZEXT_B: case RM::ZEXT_H: case RM::SEXT_B: case RM::SEXT_H:
    return true;
  default:
    return false;
  }
}

class RMPreCoalesceSink : public MachineFunctionPass {
public:
  static char ID;
  RMPreCoalesceSink() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override {
    return "RM pre-coalescing ALU sink";
  }

  bool runOnMachineFunction(MachineFunction &MF) override;
};

} // namespace

char RMPreCoalesceSink::ID = 0;

bool RMPreCoalesceSink::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  // 调试开关：RM_NO_COPY_SINK=1 时整个 pass 不生效（A/B 对比用）。
  if (getenv("RM_NO_COPY_SINK"))
    return false;
  MachineRegisterInfo &MRI = MF.getRegInfo();
  if (!MRI.isSSA())
    return false;

  struct PendingMove {
    MachineInstr *MI;
    MachineInstr *Where; // 移到这条指令之前
  };
  SmallVector<PendingMove, 16> Moves;

  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      if (!isSimpleAlu(MI.getOpcode()))
        continue;
      if (MI.isBundledWithPred() || MI.isBundledWithSucc())
        continue;
      if (MI.hasUnmodeledSideEffects() || MI.isBarrier() || MI.isCall())
        continue;

      // 唯一的虚拟寄存器定义。
      Register Def;
      unsigned NumDefs = 0;
      bool BadDef = false;
      for (const MachineOperand &MO : MI.defs()) {
        if (!MO.isReg() || !MO.getReg())
          continue;
        if (!MO.getReg().isVirtual()) {
          BadDef = true;
          break;
        }
        Def = MO.getReg();
        ++NumDefs;
      }
      if (BadDef || NumDefs != 1)
        continue;
      if (!MRI.hasOneNonDBGUse(Def))
        continue;

      // 唯一使用者。
      MachineInstr *User = nullptr;
      for (MachineInstr &U : MRI.use_instructions(Def)) {
        if (U.isDebugInstr())
          continue;
        User = &U;
        break;
      }
      if (!User)
        continue;

      // 目标位置：同块 COPY 之前；PHI 使用者则沉到本块末尾（phi elimination
      // 把回边拷贝追加在 terminator 之前）。
      MachineInstr *Where = nullptr;
      if (User->isCopy() && User->getParent() == &MBB &&
          User->getNumOperands() >= 2 && User->getOperand(1).isReg() &&
          User->getOperand(1).getReg() == Def) {
        Where = User;
      } else if (User->isPHI()) {
        // M3: MBB must actually be a predecessor of the PHI's block.
        // Sinking to the terminator of a block that does not reach the PHI
        // would move the instruction across an edge it never traverses.
        if (MBB.isSuccessor(User->getParent()) &&
            MBB.getFirstTerminator() != MBB.end())
          Where = &*MBB.getFirstTerminator();
      }
      if (!Where)
        continue;
      if (Where == MI.getNextNode())
        continue; // 已经相邻，不用动。

      // 本指令的源寄存器（含隐式使用）。
      SmallVector<Register, 4> SrcRegs;
      for (const MachineOperand &MO : MI.uses())
        if (MO.isReg() && MO.getReg())
          SrcRegs.push_back(MO.getReg());

      // 检查 [next(MI), Where) 之间的指令。
      bool Blocked = false, CrossedSrcUse = false;
      for (MachineInstr *J = MI.getNextNode(); J && J != Where;
           J = J->getNextNode()) {
        if (J->isPHI() || J->isTerminator() || J->isBarrier() || J->isCall() ||
            J->isInlineAsm() || J->hasUnmodeledSideEffects()) {
          Blocked = true;
          break;
        }
        // J 不能定义 MI 用到的任何寄存器（WAR）：否则后移会读到新值。
        for (const MachineOperand &MO : J->defs()) {
          if (MO.isReg() && MO.getReg() &&
              llvm::is_contained(SrcRegs, MO.getReg())) {
            Blocked = true;
            break;
          }
        }
        if (Blocked)
          break;
        // J 使用 MI 的源寄存器 → 正是阻止 coalescing 的那次读。
        for (const MachineOperand &MO : J->uses())
          if (MO.isReg() && MO.getReg() &&
              llvm::is_contained(SrcRegs, MO.getReg())) {
            CrossedSrcUse = true;
            break;
          }
      }
      if (Blocked || !CrossedSrcUse)
        continue;
      Moves.push_back({&MI, Where});
    }
  }

  if (Moves.empty())
    return false;

  for (PendingMove &M : Moves) {
    MachineBasicBlock *MBB = M.MI->getParent();
    MBB->splice(M.Where->getIterator(), MBB, M.MI->getIterator());
  }
  // M4: 后移改变了"最后一次使用"的位置，旧的 kill 标志不再成立。
  // 不能只清被移动指令中源寄存器的标志：splice 跨越的区间里，任何虚拟
  // 寄存器的最后一次使用位置都可能变了（包括 D 的定义/使用）。保守做法：
  // 对每个受影响的 MBB 中出现的全部虚拟寄存器清 kill 标志。
  for (PendingMove &M : Moves) {
    MachineBasicBlock *MBB = M.MI->getParent();
    for (MachineInstr &I : *MBB) {
      for (MachineOperand &MO : I.operands()) {
        if (MO.isReg() && MO.getReg().isVirtual())
          MRI.clearKillFlags(MO.getReg());
      }
    }
  }
  return true;
}

FunctionPass *llvm::createRMPreCoalesceSinkPass() {
  return new RMPreCoalesceSink();
}

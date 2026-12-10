//===- RMCSelCondFold.cpp - fold the csel condition copy into its producer -*-===//
//
// csel/cmov 的条件必须来自保留的条件传送寄存器 r15(c15)。DAG 层把条件选择降成
// CSEL_CG 伪指令，AsmPrinter 再展开成两条：
//
//     mv   r15, cond
//     csel rd, rs1, rs2, c15
//
// 于是每个条件选择都多一条 mv。实际上 cond 几乎总是同一条基本块里某条比较
// 指令（flt.d / sltu / seqz ...）的结果——把那条指令的目的寄存器直接改成 r15，
// 并让所有消费者直接读 r15，这几条 mv 就都没了。
//
// 本 pass 在寄存器分配之前运行（机器函数仍是 SSA，虚拟寄存器单定义、使用计数
// 精确）。只做完全安全的情况：
//   * 条件必须是虚拟寄存器；它的定义点与全部使用都在同一个基本块内；
//   * 全部使用都必须是 CSEL_CG 的条件操作数（第 3 个操作数）；
//   * 定义点写的是普通 GPR 虚拟寄存器，且它所在的寄存器类里确实有 r15；
//   * 定义点到最后一个使用之间不许出现任何对 r15 的读或写——既保证不会踩到别的
//     已折叠的条件，也保证后面再折叠时不会踩到这一条（扫描的是当时的 IR，
//     之前的折叠已经落成 r15 操作数，所以会被看到）。
//
// 折叠后 AsmPrinter 看到条件操作数已经是 r15，只发一条 csel。
//
//===----------------------------------------------------------------------===//

#include "RM.h"
#include "RMCSelCondFold.h"
#include "RMSubtarget.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineOperand.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#include <iterator>

using namespace llvm;

namespace {

class RMCSelCondFold : public MachineFunctionPass {
public:
  static char ID;
  RMCSelCondFold() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    const TargetRegisterInfo &TRI = *MF.getSubtarget().getRegisterInfo();
    MachineRegisterInfo &MRI = MF.getRegInfo();
    bool Changed = false;
    const bool Dbg = getenv("RM_CSEL_FOLD_DEBUG") != nullptr;
    unsigned Seen = 0, Folded = 0, UsesFolded = 0;

    for (MachineBasicBlock &MBB : MF) {
      for (MachineInstr &MI : MBB) {
        if (MI.getOpcode() != RM::CSEL_CG)
          continue;
        ++Seen;
        // CSEL_CG: 0=rd 1=rs1 2=rs2 3=cond
        MachineOperand &Cond = MI.getOperand(3);
        if (!Cond.isReg())
          continue;
        Register CondReg = Cond.getReg();
        if (!CondReg.isVirtual())
          continue;
        MachineInstr *Def = MRI.getVRegDef(CondReg);
        if (!Def || Def->getParent() != &MBB)
          continue;
        if (Def->getNumExplicitDefs() != 1)
          continue;
        // 注意：RegisterClass::contains(Reg) 只接受物理寄存器；虚拟寄存器要问 MRI
        // 拿它的寄存器类，再确认这个类里确实有 r15（否则改目的寄存器会非法）。
        MachineOperand &DefOp = Def->getOperand(0);
        if (!DefOp.isReg() || !DefOp.isDef() || !DefOp.getReg().isVirtual())
          continue;
        if (!MRI.getRegClass(DefOp.getReg())->contains(RM::R15))
          continue;

        // 所有使用者都必须是同一基本块里的 CSEL_CG 条件操作数。
        SmallVector<MachineOperand *, 4> Uses;
        bool AllUsesAreCselCond = true;
        for (MachineOperand &U : MRI.use_operands(CondReg)) {
          MachineInstr *UI = U.getParent();
          if (!UI || UI->getOpcode() != RM::CSEL_CG || U.getOperandNo() != 3 ||
              UI->getParent() != &MBB) {
            AllUsesAreCselCond = false;
            break;
          }
          Uses.push_back(&U);
        }
        if (!AllUsesAreCselCond || Uses.empty())
          continue;

        // 定义点 -> 最后一个使用之间不许碰 r15。
        MachineInstr *LastUse = Uses.back()->getParent();
        bool Clash = false;
        for (auto It = std::next(Def->getIterator()); &*It != LastUse; ++It) {
          if (It->modifiesRegister(RM::R15, &TRI) ||
              It->readsRegister(RM::R15, &TRI)) {
            Clash = true;
            break;
          }
        }
        if (Clash)
          continue;

        // 目的寄存器直接改成 r15，所有使用也改读 r15。
        // 虚拟寄存器的使用/定义链由 MachineOperand::setReg 维护。
        DefOp.setReg(RM::R15);
        for (MachineOperand *U : Uses)
          U->setReg(RM::R15);
        Changed = true;
        ++Folded;
        UsesFolded += Uses.size();
      }
    }
    if (Dbg)
      errs() << "RMCSelCondFold: " << MF.getName() << " csel=" << Seen
             << " folded_defs=" << Folded << " folded_uses=" << UsesFolded
             << "\n";
    return Changed;
  }
};

} // namespace

char RMCSelCondFold::ID = 0;

FunctionPass *llvm::createRMCSelCondFoldPass() { return new RMCSelCondFold(); }

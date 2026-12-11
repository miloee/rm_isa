//===- RMPairMem.cpp - pair adjacent 64-bit loads/stores into ldp/stp -----===//
//
// RM 有两条成对访存指令（ADR-001 访存）：
//
//     ldp rd, imm(base)   ; rd <- [base+imm], rd+1 <- [base+imm+8]
//     stp rd, imm(base)   ; [base+imm] <- rd, [base+imm+8] <- rd+1
//
// 它们要求两个寄存器**物理相邻**（rd 与 rd+1），所以没法在 DAG 层简单匹配——
// 必须让寄存器分配器知道"这两个值要挨着"。本 pass 在**寄存器分配之后**运行
// （物理寄存器已经定下来），把已经天然相邻的 ld/ld、sd/sd 合并成 ldp/stp。
//
// 真正带来收益的场景是序言/尾声的 callee-saved 保存恢复：CSR_RM 是
// r8..r14、r19、r29..r36，RMFrameLowering::assignCalleeSavedSpillSlots 又刻意
// 让"寄存器升序 <=> 槽偏移升序"，于是相邻两条就是一次成对访存。
//
// 注意 LD 与 SD 的操作数顺序不同（表定义决定）：
//     SD: 0=imm, 1=base, 2=值        （没有 def）
//     LD: 0=rd(def), 1=imm, 2=base
// 合并出来的 STP/LDP 沿用同样的顺序。
//
// 匹配条件（同一基本块、相邻两条）：
//   * 两条 opcode 相同，都是 RM::LD 或都是 RM::SD；
//   * 基址寄存器相同（物理寄存器）；
//   * 偏移相差恰好 8（两种顺序都接受）；
//   * 数据寄存器是 (rd, rd+1)，rd 不为 63（r63 是零寄存器，不能成对）；
//   * 基址不能落在这一对寄存器里（ldp/stp 只按原值算一次地址）。
//
//===----------------------------------------------------------------------===//

#include "RM.h"
#include "RMPairMem.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

using namespace llvm;

namespace {

class RMPairMem : public MachineFunctionPass {
public:
  static char ID;
  RMPairMem() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    const RMInstrInfo &TII = *MF.getSubtarget<RMSubtarget>().getInstrInfo();
    bool Changed = false;
    unsigned Folded = 0, Seen = 0;
    const bool Dbg = getenv("RM_PAIR_DEBUG") != nullptr;

    for (MachineBasicBlock &MBB : MF) {
      for (auto It = MBB.begin(), E = MBB.end(); It != E;) {
        MachineInstr &MI = *It;
        auto NextIt = std::next(It);
        if (NextIt == E)
          break;
        const bool IsLoad = MI.getOpcode() == RM::LD;
        const bool IsStore = MI.getOpcode() == RM::SD;
        if (!IsLoad && !IsStore) {
          It = NextIt;
          continue;
        }
        ++Seen;
        MachineInstr &Next = *NextIt;
        It = NextIt;
        if (Next.getOpcode() != MI.getOpcode())
          continue;

        // 按各自的操作数顺序取出 (imm, base, value)。
        auto Fields = [IsLoad](MachineInstr &M, int64_t &Imm, Register &Base,
                               Register &Val) -> bool {
          const unsigned OffIdx = IsLoad ? 1 : 0;
          const unsigned BaseIdx = IsLoad ? 2 : 1;
          const unsigned ValIdx = IsLoad ? 0 : 2;
          const MachineOperand &Off = M.getOperand(OffIdx);
          const MachineOperand &B = M.getOperand(BaseIdx);
          const MachineOperand &V = M.getOperand(ValIdx);
          if (!Off.isImm() || !B.isReg() || !V.isReg())
            return false;
          if (!B.getReg().isPhysical() || !V.getReg().isPhysical())
            return false;
          Imm = Off.getImm();
          Base = B.getReg();
          Val = V.getReg();
          return true;
        };
        int64_t Imm0, Imm1;
        Register Base0, Base1, Val0, Val1;
        if (!Fields(MI, Imm0, Base0, Val0))
          continue;
        if (!Fields(Next, Imm1, Base1, Val1))
          continue;
        if (Base0 != Base1)
          continue;
        const bool Ascending = (Imm1 == Imm0 + 8);
        const bool Descending = (Imm1 == Imm0 - 8);
        if (!Ascending && !Descending)
          continue;
        unsigned N0 = Val0.id(), N1 = Val1.id();
        if (N0 == RM::R63 || N1 == RM::R63)
          continue;

        // 归一化成 (低寄存器, 低偏移)。
        Register LoReg;
        int64_t LoOff;
        if (Ascending) {
          if (N1 != N0 + 1)
            continue;
          LoReg = Val0;
          LoOff = Imm0;
        } else {
          if (N0 != N1 + 1)
            continue;
          LoReg = Val1;
          LoOff = Imm1;
        }
        // 基址不能落在这一对寄存器里：ldp/stp 只按"原值"算一次地址，而两条
        // 独立指令是串行执行的（例如 ld r8,8(r9) / ld r9,16(r9) 的第二条用
        // 的是已经被覆盖的 r9，合并后语义会变）。
        if (Base0 == LoReg || Base0.id() == LoReg.id() + 1)
          continue;

        unsigned NewOpc = IsLoad ? RM::LDP : RM::STP;
        MachineInstrBuilder B = BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(NewOpc));
        if (IsLoad) {
          B.addReg(LoReg, RegState::Define).addImm(LoOff).addReg(Base0);
        } else {
          B.addImm(LoOff).addReg(Base0).addReg(LoReg);
        }
        It = std::next(NextIt); // 在 erase 之前取好后续迭代器
        MI.eraseFromParent();
        Next.eraseFromParent();
        ++Folded;
        Changed = true;
      }
    }

    if (Dbg)
      errs() << "RMPairMem: " << MF.getName() << " ld/sd=" << Seen
             << " folded=" << Folded << "\n";
    return Changed;
  }
};

} // namespace

char RMPairMem::ID = 0;

FunctionPass *llvm::createRMPairMemPass() { return new RMPairMem(); }

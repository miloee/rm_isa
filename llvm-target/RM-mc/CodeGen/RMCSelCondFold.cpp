//===- RMCSelCondFold.cpp - fold the csel condition copy into its producer -*-===//
//
// csel/cmov 的条件必须来自保留的条件传送寄存器 r15(c15)。DAG 层把条件选择降成
// CSEL_CG 伪指令，AsmPrinter 再展开成两条：
//
//     mv   r15, cond
//     csel rd, rs1, rs2, c15
//
// 于是每个条件选择都多一条 mv。实际上 cond 几乎总是同一条基本块里某条比较
// 指令（flt.d / slt / xori ...）的结果、而且在 SSA 里只有一个使用者——把那条
// 指令的目的寄存器直接改成 r15 就能省掉这条 mv。
//
// 本 pass 在寄存器分配之前运行（机器函数仍是 SSA，虚拟寄存器单定义、使用计数
// 精确）。只做完全安全的情况：
//   * 条件必须是虚拟寄存器，且只被这一个 CSEL_CG 使用；
//   * 定义点必须与 CSEL_CG 在同一基本块内，且写在 CSEL_CG 之前；
//   * 定义点写的是普通 GPR 虚拟寄存器；
//   * 定义点到 CSEL_CG 之间不许出现任何对 r15 的读或写——这既保证不会踩到别的
//     已折叠的条件，也保证后面再折叠时不会踩到这一条（扫描的是当时的 IR，
//     之前的折叠已经落成 r15 操作数，所以会被看到）。
//
// 折叠后 AsmPrinter 看到条件操作数已经是 r15，只发一条 csel。
//
//===----------------------------------------------------------------------===//

#include "RM.h"
#include "RMCSelCondFold.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstr.h"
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
    unsigned Seen = 0, Folded = 0;
    unsigned RNotReg = 0, RPhys = 0, RMulti = 0, ROther = 0, RNDef = 0, RCls = 0, ROrder = 0, RClash = 0;

    for (MachineBasicBlock &MBB : MF) {
      for (MachineInstr &MI : MBB) {
        if (MI.getOpcode() != RM::CSEL_CG)
          continue;
        ++Seen;
        // CSEL_CG: 0=rd 1=rs1 2=rs2 3=cond
        MachineOperand &Cond = MI.getOperand(3);
        if (!Cond.isReg()) { ++RNotReg; continue; }
        Register CondReg = Cond.getReg();
        if (!CondReg.isVirtual()) { ++RPhys; continue; }
        if (!MRI.hasOneUse(CondReg)) { ++RMulti; continue; }
        MachineInstr *Def = MRI.getVRegDef(CondReg);
        if (!Def || Def->getParent() != &MBB) { ++ROther; continue; }
        if (Def->getNumExplicitDefs() != 1) { ++RNDef; continue; }
        MachineOperand &DefOp = Def->getOperand(0);
        if (!DefOp.isReg() || !DefOp.isDef()) { ++RNDef; continue; }
        Register DefReg = DefOp.getReg();
        // 注意：RegisterClass::contains(Reg) 只接受物理寄存器；虚拟寄存器要问 MRI
        // 拿它的寄存器类，再确认这个类里确实有 r15（否则改目的寄存器会非法）。
        if (!DefReg.isVirtual() || !MRI.getRegClass(DefReg)->contains(RM::R15)) {
          ++RCls;
          continue;
        }
        // 定义点必须在 CSEL_CG 之前（SSA 里同块定义必然如此，仍做一次确认）。
        bool DefBefore = false;
        for (MachineInstr &X : MBB)
          if (&X == Def) {
            DefBefore = true;
            break;
          } else if (&X == &MI)
            break;
        if (!DefBefore) { ++ROrder; continue; }
        // 定义点 -> CSEL_CG 之间不许碰 r15。
        bool Clash = false;
        for (auto It = std::next(Def->getIterator()); &*It != &MI; ++It) {
          if (It->modifiesRegister(RM::R15, &TRI) ||
              It->readsRegister(RM::R15, &TRI)) {
            Clash = true;
            break;
          }
        }
        if (Clash) { ++RClash; continue; }

        // 目的寄存器直接改成 r15：虚拟寄存器的使用/定义链由 setReg 维护。
        DefOp.setReg(RM::R15);
        Cond.setReg(RM::R15);
        Changed = true;
        ++Folded;
      }
    }
    if (Dbg)
      errs() << "RMCSelCondFold: " << MF.getName() << " csel=" << Seen
             << " folded=" << Folded << " [notreg=" << RNotReg << " phys=" << RPhys
             << " multi=" << RMulti << " otherbb=" << ROther << " ndef=" << RNDef
             << " cls=" << RCls << " order=" << ROrder << " clash=" << RClash << "]\n";
    return Changed;
  }
};

} // namespace

char RMCSelCondFold::ID = 0;

FunctionPass *llvm::createRMCSelCondFoldPass() { return new RMCSelCondFold(); }

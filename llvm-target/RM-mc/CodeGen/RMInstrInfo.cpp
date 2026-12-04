//===- RMInstrInfo.cpp - RM Instruction Information -------*- C++ -*-===//
#include "RMInstrInfo.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"

using namespace llvm;

#define GET_INSTRINFO_CTOR_DTOR
#include "RMGenInstrInfo.inc"

RMInstrInfo::RMInstrInfo(const RMSubtarget &STI)
    : RMGenInstrInfo(STI, *STI.getRegisterInfo(), RM::ADJCALLSTACKDOWN,
                      RM::ADJCALLSTACKUP, 0, RM::RET),
      RegisterInfo() {}

void RMInstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                              MachineBasicBlock::iterator Position,
                              const DebugLoc &DL, Register DestinationRegister,
                              Register SourceRegister, bool KillSource,
                              bool RenamableDest, bool RenamableSrc) const {
  if (!RM::GPRRegClass.contains(DestinationRegister, SourceRegister))
    llvm_unreachable("Cannot copy between special registers");
  BuildMI(MBB, Position, DL, get(RM::MV))
      .addReg(DestinationRegister, RegState::Define | getRenamableRegState(RenamableDest))
      .addReg(SourceRegister, getKillRegState(KillSource) | getRenamableRegState(RenamableSrc));
}

void RMInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator Position,
    Register SourceRegister, bool IsKill, int FrameIndex,
    const TargetRegisterClass *RegisterClass, Register VReg,
    MachineInstr::MIFlag Flags) const {
  // SD 的操作数顺序：imm12(帧偏移, 待消解), 基址(sp), 被存的值
  BuildMI(MBB, Position, DebugLoc(), get(RM::SD))
      .addFrameIndex(FrameIndex)
      .addReg(RM::R18)
      .addReg(SourceRegister, getKillRegState(IsKill));
}

void RMInstrInfo::loadRegFromStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator Position,
    Register DestinationRegister, int FrameIndex,
    const TargetRegisterClass *RegisterClass, Register VReg,
    unsigned SubReg, MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, Position, DebugLoc(), get(RM::LD), DestinationRegister)
      .addFrameIndex(FrameIndex)
      .addReg(RM::R18);
}

namespace {
bool isRMCondBranch(unsigned Opc) {
  return Opc == RM::BEQ || Opc == RM::BNE || Opc == RM::BLT ||
         Opc == RM::BGE || Opc == RM::BLTU || Opc == RM::BGEU;
}
} // namespace

// 分支分析：BranchFolding / MachineBlockPlacement / 尾合并依赖这些钩子。
// 未实现时 CoreMark 的机器基本块数比 RISC-V 后端多 ~55%、无条件跳转多 ~40%。
//
// 契约与编码约定：
//  * 条件分支（BEQ..BGEU）允许 fall-through；指令定义里 isBarrier=0。
//  * RET / BRIND 等无法用 "两路 + Cond" 描述的终止指令返回 true（不可分析），
//    否则 verifier 会按 fall-through 处理并报错。
//  * Cond 由本目标自定义：Cond[0] = 条件分支 opcode（Imm），
//    Cond[1]/Cond[2] = BEQ..BGEU 的两个比较寄存器。
//  * 从块尾向前扫描：先遇到 B 记为无条件目标，再遇到条件分支则把 B 的目标
//    记为 FBB、条件目标记为 TBB（即 [cond T][B F] 形态）。
bool RMInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                MachineBasicBlock *&TBB,
                                MachineBasicBlock *&FBB,
                                SmallVectorImpl<MachineOperand> &Cond,
                                bool AllowModify) const {
  TBB = nullptr;
  FBB = nullptr;
  Cond.clear();

  bool HaveUncond = false;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (!I->isTerminator())
      break; // 已越过分支指令，分析结束
    if (!I->isBranch())
      return true; // RET/BRIND 等：不可分析

    unsigned Opc = I->getOpcode();
    if (Opc == RM::B) {
      if (HaveUncond || !Cond.empty())
        return true; // 连续两条无条件分支：非常规形态，放弃
      TBB = I->getOperand(0).getMBB();
      HaveUncond = true;
      continue;
    }
    if (!isRMCondBranch(Opc))
      return true;
    if (!Cond.empty())
      return true; // 连续两条条件分支：放弃分析
    // 条件分支：[cond T] 单独出现时 FBB 为空（fall-through）；
    // 若下面还有一条 B，则它的目标成为 FBB。
    FBB = TBB;
    TBB = I->getOperand(2).getMBB();
    Cond.push_back(MachineOperand::CreateImm(Opc));
    Cond.push_back(MachineOperand::CreateReg(I->getOperand(0).getReg(), false));
    Cond.push_back(MachineOperand::CreateReg(I->getOperand(1).getReg(), false));
  }
  (void)AllowModify;
  return false;
}

bool RMInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  if (Cond.empty() || !Cond[0].isImm())
    return true;
  unsigned Opc = Cond[0].getImm();
  unsigned NewOpc;
  switch (Opc) {
  case RM::BEQ:  NewOpc = RM::BNE;  break;
  case RM::BNE:  NewOpc = RM::BEQ;  break;
  case RM::BLT:  NewOpc = RM::BGE;  break;
  case RM::BGE:  NewOpc = RM::BLT;  break;
  case RM::BLTU: NewOpc = RM::BGEU; break;
  case RM::BGEU: NewOpc = RM::BLTU; break;
  default: return true;
  }
  Cond[0].setImm(NewOpc);
  return false;
}

// 删除块尾的分支指令（条件分支或 B），返回删除条数。
unsigned RMInstrInfo::removeBranch(MachineBasicBlock &MBB,
                                   int *BytesRemoved) const {
  unsigned Count = 0;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    unsigned Opc = I->getOpcode();
    if (Opc != RM::B && !isRMCondBranch(Opc))
      break;
    I->eraseFromParent();
    ++Count;
    I = MBB.end();
  }
  if (BytesRemoved)
    *BytesRemoved = Count * 4;
  return Count;
}

// 按 Cond 插入分支：Cond 空 = 无条件；FBB 非空 = 条件分支 + 无条件分支。
unsigned RMInstrInfo::insertBranch(MachineBasicBlock &MBB,
                                   MachineBasicBlock *TBB,
                                   MachineBasicBlock *FBB,
                                   ArrayRef<MachineOperand> Cond,
                                   const DebugLoc &DL,
                                   int *BytesAdded) const {
  unsigned Num = 0;
  if (Cond.empty()) {
    if (TBB) {
      BuildMI(MBB, MBB.end(), DL, get(RM::B)).addMBB(TBB);
      Num = 1;
    }
  } else {
    unsigned Opc = Cond[0].getImm();
    BuildMI(MBB, MBB.end(), DL, get(Opc))
        .add(Cond[1])
        .add(Cond[2])
        .addMBB(TBB);
    Num = 1;
    if (FBB) {
      BuildMI(MBB, MBB.end(), DL, get(RM::B)).addMBB(FBB);
      Num = 2;
    }
  }
  if (BytesAdded)
    *BytesAdded = Num * 4;
  return Num;
}

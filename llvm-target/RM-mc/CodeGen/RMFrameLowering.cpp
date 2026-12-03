//===- RMFrameLowering.cpp - RM Frame Lowering -------------*- C++ -*-===//
#include "RMFrameLowering.h"
#include "RMMachineFunctionInfo.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"

using namespace llvm;

static void adjustSP(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                     const DebugLoc &DL, const RMFrameLowering &TFI,
                     int64_t Amount, const RMInstrInfo &TII) {
  MachineFunction &MF = *MBB.getParent();
  if (Amount >= -2048 && Amount <= 2047) {
    BuildMI(MBB, I, DL, TII.get(RM::ADDI), RM::R18)
        .addReg(RM::R18)
        .addImm(Amount);
    return;
  }
  // 大偏移：lu12i + add（32 位立即数范围内）
  BuildMI(MBB, I, DL, TII.get(RM::LU12I), RM::R53).addImm(Amount);
  BuildMI(MBB, I, DL, TII.get(RM::ADD), RM::R18)
      .addReg(RM::R18)
      .addReg(RM::R53);
}

void RMFrameLowering::processFunctionBeforeFrameFinalized(
    MachineFunction &MF, RegScavenger * /*RS*/) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  if (!MFI.hasCalls())
    return;
  auto *FI = MF.getInfo<RMMachineFunctionInfo>();
  if (FI && FI->getRARegSaveIndex() < 0) {
    int Idx = MFI.CreateStackObject(8, Align(8), /*isSpillSlot=*/false);
    FI->setRARegSaveIndex(Idx);
  }
}

void RMFrameLowering::emitPrologue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {
  errs() << "DBG_FL prologue stack=" << MF.getFrameInfo().getStackSize()
         << " calls=" << MF.getFrameInfo().hasCalls() << "\n";
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();
  uint64_t StackSize = MFI.getStackSize();
  if (!StackSize && !MFI.adjustsStack())
    return;
  adjustSP(MBB, MBBI, DL, *this, -(int64_t)StackSize, TII);
  // 有调用时保存 ra 到专用栈槽
  const auto *FI = MF.getInfo<RMMachineFunctionInfo>();
  if (FI && FI->getRARegSaveIndex() >= 0) {
    int64_t Off = MFI.getObjectOffset(FI->getRARegSaveIndex()) +
                  (int64_t)MFI.getStackSize();
    BuildMI(MBB, MBBI, DL, TII.get(RM::SD))
        .addImm(Off)
        .addReg(RM::R18)
        .addReg(RM::R16);
  }
}

void RMFrameLowering::emitEpilogue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {
  errs() << "DBG_FL epilogue stack=" << MF.getFrameInfo().getStackSize()
         << " calls=" << MF.getFrameInfo().hasCalls() << "\n";
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  if (MBBI == MBB.end())
    return;
  DebugLoc DL = MBBI->getDebugLoc();
  uint64_t StackSize = MFI.getStackSize();
  if (!StackSize && !MFI.adjustsStack())
    return;
  // 先恢复 ra，再回退 sp
  const auto *FI = MF.getInfo<RMMachineFunctionInfo>();
  if (FI && FI->getRARegSaveIndex() >= 0) {
    int64_t Off = MFI.getObjectOffset(FI->getRARegSaveIndex()) +
                  (int64_t)MFI.getStackSize();
    BuildMI(MBB, MBBI, DL, TII.get(RM::LD), RM::R16)
        .addImm(Off)
        .addReg(RM::R18);
  }
  adjustSP(MBB, MBBI, DL, *this, (int64_t)StackSize, TII);
}

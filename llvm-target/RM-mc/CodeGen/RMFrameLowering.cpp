//===- RMFrameLowering.cpp - RM Frame Lowering -------------*- C++ -*-===//
#include "RMFrameLowering.h"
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

void RMFrameLowering::emitPrologue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();
  uint64_t StackSize = MFI.getStackSize();
  if (!StackSize && !MFI.adjustsStack())
    return;
  adjustSP(MBB, MBBI, DL, *this, -(int64_t)StackSize, TII);
}

void RMFrameLowering::emitEpilogue(MachineFunction &MF,
                                   MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const RMInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  if (MBBI == MBB.end())
    return;
  DebugLoc DL = MBBI->getDebugLoc();
  uint64_t StackSize = MFI.getStackSize();
  if (!StackSize && !MFI.adjustsStack())
    return;
  adjustSP(MBB, MBBI, DL, *this, (int64_t)StackSize, TII);
}

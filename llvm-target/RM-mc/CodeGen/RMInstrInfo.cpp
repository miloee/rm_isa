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
  const MachineFunction &MF = *MBB.getParent();
  (void)MF;
  BuildMI(MBB, Position, DebugLoc(), get(RM::SD))
      .addReg(SourceRegister, getKillRegState(IsKill))
      .addFrameIndex(FrameIndex)
      .addReg(RM::R18);
}

void RMInstrInfo::loadRegFromStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator Position,
    Register DestinationRegister, int FrameIndex,
    const TargetRegisterClass *RegisterClass, Register VReg,
    unsigned SubReg, MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, Position, DebugLoc(), get(RM::LD))
      .addReg(DestinationRegister, RegState::Define)
      .addFrameIndex(FrameIndex)
      .addReg(RM::R18);
}

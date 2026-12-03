//===- RMFrameLowering.h - RM Frame Lowering ---------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMFRAMELOWERING_H
#define LLVM_LIB_TARGET_RM_RMFRAMELOWERING_H

#include "llvm/CodeGen/TargetFrameLowering.h"

namespace llvm {
class RMSubtarget;

class RMFrameLowering : public TargetFrameLowering {
  const RMSubtarget &STI;

public:
  explicit RMFrameLowering(const RMSubtarget &Subtarget)
      : TargetFrameLowering(StackGrowsDown, /*StackAlignment=*/Align(8),
                            /*LocalAreaOffset=*/0),
        STI(Subtarget) {}

  void processFunctionBeforeFrameFinalized(MachineFunction &MF,
                                           RegScavenger *RS) const override;
  void emitPrologue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
  void emitEpilogue(MachineFunction &MF, MachineBasicBlock &MBB) const override;

  // M6: the outgoing argument area of every call site is reserved as part of
  // this function's stack frame (hasReservedCallFrame() defaults to
  // !hasFP(), and hasFP() is always false for RM), so the call-frame pseudos
  // only have to disappear: the prologue already subtracted the whole frame,
  // including MaxCallFrameSize.
  MachineBasicBlock::iterator
  eliminateCallFramePseudoInstr(MachineFunction &MF, MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator MI) const override;

protected:
  bool hasFPImpl(const MachineFunction &MF) const override { return false; }
};

} // namespace llvm

#endif

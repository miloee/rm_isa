//===- RMRegisterInfo.h - RM Register Information ---------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMREGISTERINFO_H
#define LLVM_LIB_TARGET_RM_RMREGISTERINFO_H

#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_REGINFO_HEADER
#include "RMGenRegisterInfo.inc"

namespace llvm {

struct RMRegisterInfo : public RMGenRegisterInfo {
  RMRegisterInfo();

  const uint16_t *getCalleeSavedRegs(const MachineFunction *MF = nullptr) const override;
  const uint32_t *getCallPreservedMask(const MachineFunction &MF,
                                       CallingConv::ID CC) const override;
  BitVector getReservedRegs(const MachineFunction &MF) const override;
  bool eliminateFrameIndex(MachineBasicBlock::iterator II, int SPAdj,
                           unsigned FIOperandNum,
                           RegScavenger *RS = nullptr) const override;
  Register getFrameRegister(const MachineFunction &MF) const override;
};

} // namespace llvm

#endif

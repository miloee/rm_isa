//===- RMSubtarget.h - RM Subtarget -----------------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMSUBTARGET_H
#define LLVM_LIB_TARGET_RM_RMSUBTARGET_H

#include "RMFrameLowering.h"
#include "RMISelLowering.h"
#include "RMInstrInfo.h"
#include "RMRegisterInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/Target/TargetMachine.h"

#define GET_SUBTARGETINFO_HEADER
#include "RMGenSubtargetInfo.inc"

namespace llvm {

class RMSubtarget : public RMGenSubtargetInfo {
  RMInstrInfo InstrInfo;
  RMFrameLowering FrameLowering;
  RMTargetLowering TLInfo;

public:
  RMSubtarget(const Triple &TT, StringRef CPU, StringRef FS,
              const TargetMachine &TM);

  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU, StringRef FS);

  const RMInstrInfo *getInstrInfo() const override { return &InstrInfo; }
  const RMFrameLowering *getFrameLowering() const override { return &FrameLowering; }
  const RMRegisterInfo *getRegisterInfo() const override {
    return &InstrInfo.getRegisterInfo();
  }
  const RMTargetLowering *getTargetLowering() const override { return &TLInfo; }

  bool enableMachineScheduler() const override { return false; }
  bool enablePostRAScheduler() const override { return false; }
};

} // namespace llvm

#endif

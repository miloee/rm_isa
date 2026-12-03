//===- RMSubtarget.cpp - RM Subtarget ---------------------*- C++ -*-===//
#include "RMSubtarget.h"
#include "RMTargetMachine.h"

using namespace llvm;

#define GET_SUBTARGETINFO_CTOR
#define GET_SUBTARGETINFO_TARGET_DESC
#include "RMGenSubtargetInfo.inc"

RMSubtarget::RMSubtarget(const Triple &TT, StringRef CPU, StringRef FS,
                         const TargetMachine &TM)
    : RMGenSubtargetInfo(TT, CPU, CPU, FS),
      InstrInfo(*this), FrameLowering(*this),
      TLInfo(TM, *this) {}

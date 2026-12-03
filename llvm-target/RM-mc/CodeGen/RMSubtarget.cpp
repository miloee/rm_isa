//===- RMSubtarget.cpp - RM Subtarget ---------------------*- C++ -*-===//
#include "RMSubtarget.h"
#include "RMTargetMachine.h"

using namespace llvm;

RMSubtarget::RMSubtarget(const Triple &TT, StringRef CPU, StringRef FS,
                         const TargetMachine &TM)
    : RMGenSubtargetInfo(TT, CPU, CPU, FS),
      InstrInfo(*this), FrameLowering(*this),
      TLInfo(TM, *this) {}

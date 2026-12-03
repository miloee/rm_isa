//===- RMTargetObjectFile.cpp - RM Object File Info --------*- C++ -*-===//
#include "RMTargetObjectFile.h"

using namespace llvm;

void RMTargetObjectFile::Initialize(MCContext &Ctx, const TargetMachine &TM) {
  TargetLoweringObjectFileELF::Initialize(Ctx, TM);
}

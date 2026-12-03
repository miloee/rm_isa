//===- RMMCAsmInfo.cpp - RM Asm Info ----------------------*- C++ -*-===//

#include "RMMCAsmInfo.h"
#include "llvm/TargetParser/Triple.h"

using namespace llvm;

RMMCAsmInfo::RMMCAsmInfo(const Triple &TT, const MCTargetOptions &Options)
    : MCAsmInfoELF(Options) {
  CodePointerSize = 4;
  CalleeSaveStackSlotSize = 8;
  CommentString = "#";
  AlignmentIsInBytes = true;
  Data64bitsDirective = ".quad\t";
  SupportsDebugInformation = false;
  UseIntegratedAssembler = true;
}

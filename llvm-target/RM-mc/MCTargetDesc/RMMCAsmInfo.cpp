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
  // Match the reference RM assembler's directive names (.word/.half rather
  // than ELF's default .long/.short) so hand-written data sections assemble.
  Data16bitsDirective = "\t.half\t";
  Data32bitsDirective = "\t.word\t";
  Data64bitsDirective = "\t.quad\t";
  SupportsDebugInformation = false;
  UseIntegratedAssembler = true;
}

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
  // M5: emit DWARF debug info (.debug_info/.debug_abbrev/.debug_line/...).
  SupportsDebugInformation = true;
  // 生成 .eh_frame（DwarfCFI）调用帧信息，供栈回溯/调试器使用。
  ExceptionsType = ExceptionHandling::DwarfCFI;
  UseIntegratedAssembler = true;
}

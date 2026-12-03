//===- RMAsmPrinter.cpp - RM Assembly Printer --------------*- C++ -*-===//
#include "RMAsmPrinter.h"
#include "RMMCInstLower.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"

using namespace llvm;

void RMAsmPrinter::emitInstruction(const MachineInstr *MI) {
  RMMCInstLower MCInstLowering(OutContext, *this);
  MCInst TmpInst;
  MCInstLowering.Lower(MI, TmpInst);
  EmitToStreamer(*OutStreamer, TmpInst);
}

//===- RMAsmPrinter.cpp - RM Assembly Printer --------------*- C++ -*-===//
#include "RMAsmPrinter.h"
#include "RM.h"
#include "RMMCInstLower.h"
#include <string>
#include "TargetInfo/RMTargetInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Pass.h"

using namespace llvm;

char RMAsmPrinter::ID = 0;

INITIALIZE_PASS(RMAsmPrinter, "rm-asm-printer", "RM Assembly Printer",
                false, false)

void RMAsmPrinter::emitInstruction(const MachineInstr *MI) {
  RMMCInstLower MCInstLowering(OutContext, *this);
  MCInst TmpInst;
  MCInstLowering.Lower(MI, TmpInst);
  EmitToStreamer(*OutStreamer, TmpInst);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMAsmPrinter() {
  RegisterAsmPrinter<RMAsmPrinter> X(getTheRMTarget());
}

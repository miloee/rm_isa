//===- RMAsmPrinter.h - RM Assembly Printer ----------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMASMPRINTER_H
#define LLVM_LIB_TARGET_RM_RMASMPRINTER_H

#include "llvm/CodeGen/AsmPrinter.h"

namespace llvm {
class MCStreamer;

class RMAsmPrinter : public AsmPrinter {
public:
  RMAsmPrinter(TargetMachine &TM, std::unique_ptr<MCAsmInfo> MAI)
      : AsmPrinter(TM, std::move(MAI)) {}

  StringRef getPassName() const override { return "RM Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override;
};
} // namespace llvm

#endif

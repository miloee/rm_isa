//===- RMAsmPrinter.h - RM Assembly Printer ----------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMASMPRINTER_H
#define LLVM_LIB_TARGET_RM_RMASMPRINTER_H

#include "llvm/CodeGen/AsmPrinter.h"

namespace llvm {
class MCStreamer;

class RMAsmPrinter : public AsmPrinter {
public:
  static char ID;

  // 本版本 LLVM 的 AsmPrinter 构造：TM + Streamer（由 RegisterAsmPrinter 传入）
  RMAsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer)) {}

  StringRef getPassName() const override { return "RM Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override;
};
} // namespace llvm

#endif

//===- RMMCInstLower.h - Lower MachineInstr to MCInst -----*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMMCINSTLOWER_H
#define LLVM_LIB_TARGET_RM_RMMCINSTLOWER_H

namespace llvm {
class AsmPrinter;
class MCContext;
class MCInst;
class MachineInstr;

class RMMCInstLower {
  MCContext &Ctx;
  AsmPrinter &Printer;

public:
  RMMCInstLower(MCContext &Ctx, AsmPrinter &Printer)
      : Ctx(Ctx), Printer(Printer) {}
  void Lower(const MachineInstr *MI, MCInst &OutMI) const;
};
} // namespace llvm

#endif

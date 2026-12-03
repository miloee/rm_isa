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


  void emitInstruction(const MachineInstr *MI) override;
  // 跳转表：在函数所在的代码段内发出 4 字节“相对表基址”的标签差表项，
  // 同段标签差由汇编器本地消解，不需要跨段重定位。
  void emitJumpTableInfo() override;
  // 跳转表（switch）：在 .rodata 里发出 8 字节绝对块地址表。

private:
  // Expands the LA_CG pseudo into auipc + 3 x addi.
  void emitAddressMaterialization(const MachineInstr *MI);
};
} // namespace llvm

#endif

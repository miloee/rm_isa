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

  // 内联汇编操作数打印。基类 AsmPrinter::PrintAsmOperand 只处理带修饰符的
  // 情形（%c/%n/%a…），对**不带修饰符的 %0** 直接返回 true（失败），于是
  // 模板里的 %0 不会被替换，报
  //   invalid operand in inline asm: 'mv r18, $1 ; jr $0'
  // 各目标都要自己覆写它来打印寄存器/立即数操作数（musl 的 CRTJMP 宏踩到）。
  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &OS) override;
  // 跳转表：在函数所在的代码段内发出 4 字节“相对表基址”的标签差表项，
  // 同段标签差由汇编器本地消解，不需要跨段重定位。
  void emitJumpTableInfo() override;
  // 跳转表（switch）：在 .rodata 里发出 8 字节绝对块地址表。

private:
  // Expands the LA_CG pseudo into auipc + 3 x addi.
  void emitAddressMaterialization(const MachineInstr *MI);
  // Expands TLS_LE_CG: lu12i(tprel) + 2 x addi + add rd, rd, tp.
  void emitTlsLeMaterialization(const MachineInstr *MI);
  // Expands GOT_CG: auipc + addi materialising the GOT slot address (PIC).
  void emitGotMaterialization(const MachineInstr *MI);
  // Expands TLS_GD_CG: auipc + addi materialising the GOT {mod,off} pair.
  void emitTlsGdMaterialization(const MachineInstr *MI);
  // Expands TLS_IE_CG: auipc + addi materialising the GOT TP-offset slot.
  void emitTlsIeMaterialization(const MachineInstr *MI);
};
} // namespace llvm

#endif

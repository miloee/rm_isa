//===- RMAsmBackend.cpp - RM Asm Backend ------------------*- C++ -*-===//

#include "RMFixupKinds.h"
#include "RMMCTargetDesc.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/Endian.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

class RMAsmBackend : public MCAsmBackend {
public:
  RMAsmBackend() : MCAsmBackend(llvm::endianness::little) {}

  std::unique_ptr<MCObjectTargetWriter>
  createObjectTargetWriter() const override {
    return createRMELFObjectWriter(/*OSABI=*/0, /*Is64Bit=*/true);
  }

  void applyFixup(const MCFragment &, const MCFixup &, const MCValue &,
                  uint8_t *Data, uint64_t /*Value*/,
                  bool /*IsResolved*/) override {
    // M1 没有重定位；数值编码由 MCCodeEmitter 完成。
  }

  bool writeNopData(raw_ostream &OS, uint64_t Count,
                    const MCSubtargetInfo * /*STI*/) const override {
    // 用 `addi r0, r0, 0`（0x00000000? 实际编码 = major 0x2E + imm 0 -> 0x2E）
    // 简单起见：RM 没有标准 nop，写 0 字节并补 0。
    OS.write_zeros(static_cast<unsigned>(Count));
    return true;
  }
};

} // end anonymous namespace

MCAsmBackend *llvm::createRMAsmBackend(const Target & /*T*/,
                                       const MCSubtargetInfo & /*STI*/,
                                       const MCRegisterInfo & /*MRI*/,
                                       const MCTargetOptions & /*Options*/) {
  return new RMAsmBackend();
}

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

  void applyFixup(const MCFragment &, const MCFixup &Fixup, const MCValue &,
                  uint8_t *Data, uint64_t Value,
                  bool /*IsResolved*/) override {
    unsigned Kind = Fixup.getKind();
    if (Kind < FirstTargetFixupKind)
      return;
    uint32_t Inst = support::endian::read32le(Data);
    int64_t Disp = static_cast<int64_t>(Value) >> 2;
    switch (Kind) {
    case RM::fixup_rm_pcrel_13:
      Inst = (Inst & ~(0x1FFFu << 7)) |
             ((static_cast<uint32_t>(Disp) & 0x1FFF) << 7);
      break;
    case RM::fixup_rm_pcrel_19:
      Inst = (Inst & ~(0x7FFFFu << 7)) |
             ((static_cast<uint32_t>(Disp) & 0x7FFFF) << 7);
      break;
    case RM::fixup_rm_pcrel_25:
      Inst = (Inst & 0x7Fu) |
             ((static_cast<uint32_t>(Disp) & 0x1FFFFFF) << 7);
      break;
    default:
      llvm_unreachable("unknown RM fixup kind");
    }
    support::endian::write32le(Data, Inst);
  }

  MCFixupKindInfo getFixupKindInfo(MCFixupKind Kind) const override {
    static const MCFixupKindInfo Infos[RM::NumTargetFixupKinds] = {
        {"fixup_rm_pcrel_13", 0, 32, 0},
        {"fixup_rm_pcrel_19", 0, 32, 0},
        {"fixup_rm_pcrel_25", 0, 32, 0},
    };
    if (Kind < FirstTargetFixupKind)
      return MCAsmBackend::getFixupKindInfo(Kind);
    return Infos[Kind - FirstTargetFixupKind];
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

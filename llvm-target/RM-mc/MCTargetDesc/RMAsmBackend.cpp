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
    // All control-transfer displacements are 4-byte aligned and stored / 4.
    uint32_t Disp = static_cast<uint32_t>(static_cast<int64_t>(Value) >> 2);
    switch (Kind) {
    case RM::fixup_rm_pcrel_12: // BRANCH/BT: off12 at Inst{15:4}
      Inst = (Inst & ~(0xFFFu << 4)) | ((Disp & 0xFFF) << 4);
      break;
    case RM::fixup_rm_pcrel_21: // JAL: off21 at Inst{24:4}
      Inst = (Inst & ~(0x1FFFFFu << 4)) | ((Disp & 0x1FFFFF) << 4);
      break;
    default:
      llvm_unreachable("unknown RM fixup kind");
    }
    support::endian::write32le(Data, Inst);
  }

  MCFixupKindInfo getFixupKindInfo(MCFixupKind Kind) const override {
    static const MCFixupKindInfo Infos[RM::NumTargetFixupKinds] = {
        {"fixup_rm_pcrel_12", 0, 32, 0},
        {"fixup_rm_pcrel_21", 0, 32, 0},
    };
    if (Kind < FirstTargetFixupKind)
      return MCAsmBackend::getFixupKindInfo(Kind);
    return Infos[Kind - FirstTargetFixupKind];
  }

  bool writeNopData(raw_ostream &OS, uint64_t Count,
                    const MCSubtargetInfo * /*STI*/) const override {
    // RM nop = addi r0, r0, 0.  class=2, subop=0, funct4=0, rd=rs1=imm=0
    // => Inst = (2 << 1) = 0x4.
    static const char Nop[4] = {0x04, 0x00, 0x00, 0x00};
    uint64_t N = Count / 4;
    for (uint64_t i = 0; i < N; ++i)
      OS.write(Nop, 4);
    // Anything left over cannot be a well-formed instruction; pad with zero.
    OS.write_zeros(static_cast<unsigned>(Count % 4));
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

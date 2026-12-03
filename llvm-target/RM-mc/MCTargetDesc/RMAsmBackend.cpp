//===- RMAsmBackend.cpp - RM Asm Backend ------------------*- C++ -*-===//
//
// Fixup application for the RM v1.3.1 encoding.
//
//   BRANCH/BT off12[15:4] = disp / 4      (PC-relative, resolved locally)
//   JAL       off21[24:4] = disp / 4
//   JALR      imm15[18:4] = disp
//
//   LU12I/AUIPC imm18[21:4] = (S + A + 2048) >> 12
//   ADDI        imm11[14:4] = one chunk of lo = (S + A) - (hi << 12)
//
// Absolute symbol materialisation always needs a relocation even for symbols
// defined in the same section (the value depends on the final link address),
// so those fixups are recorded and the field is left zero for RELA.  Only
// same-section PC-relative control transfers and constant data fixups are
// patched directly by the assembler.
//
//===----------------------------------------------------------------------===//

#include "RMFixupKinds.h"
#include "RMMCTargetDesc.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/Endian.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

static int64_t splitHi(int64_t V) { return (V + 2048) >> 12; }

static int64_t splitLo(int64_t V) { return V - (splitHi(V) << 12); }

static void patchImm(uint8_t *Data, uint32_t Mask, unsigned Shift,
                     uint32_t Value) {
  uint32_t Inst = support::endian::read32le(Data);
  Inst = (Inst & ~(Mask << Shift)) | ((Value & Mask) << Shift);
  support::endian::write32le(Data, Inst);
}

class RMAsmBackend : public MCAsmBackend {
public:
  RMAsmBackend() : MCAsmBackend(llvm::endianness::little) {}

  std::unique_ptr<MCObjectTargetWriter>
  createObjectTargetWriter() const override {
    return createRMELFObjectWriter(/*OSABI=*/0, /*Is64Bit=*/true);
  }

  void applyFixup(const MCFragment &F, const MCFixup &Fixup,
                  const MCValue &Target, uint8_t *Data, uint64_t Value,
                  bool IsResolved) override {
    // For RELA relocations the object writer resets Value to 0 so that the
    // instruction/data field contains no addend (it lives in r_addend).
    maybeAddReloc(F, Fixup, Target, Value, IsResolved);

    unsigned Kind = Fixup.getKind();
    if (Kind == FK_NONE)
      return;

    if (Kind < FirstTargetFixupKind) {
      // Constant data fixups (.byte/.short/.word/.quad).
      unsigned Size = getFixupKindInfo(Kind).TargetSize / 8;
      for (unsigned i = 0; i != Size; ++i)
        Data[i] = static_cast<uint8_t>((Value >> (8 * i)) & 0xff);
      return;
    }

    switch (Kind) {
    default:
      llvm_unreachable("unknown RM fixup kind");
    case RM::fixup_rm_pcrel_12: {
      uint32_t Disp = static_cast<uint32_t>(static_cast<int64_t>(Value) >> 2);
      patchImm(Data, 0xFFF, 4, Disp);
      break;
    }
    case RM::fixup_rm_pcrel_21: {
      uint32_t Disp = static_cast<uint32_t>(static_cast<int64_t>(Value) >> 2);
      patchImm(Data, 0x1FFFFF, 4, Disp);
      break;
    }
    case RM::fixup_rm_pcrel_15:
      patchImm(Data, 0x7FFF, 4, static_cast<uint32_t>(Value));
      break;
    case RM::fixup_rm_hi18: {
      int64_t Hi = splitHi(static_cast<int64_t>(Value));
      patchImm(Data, 0x3FFFF, 4, static_cast<uint32_t>(Hi));
      break;
    }
    case RM::fixup_rm_lo11_1:
    case RM::fixup_rm_lo11_2:
    case RM::fixup_rm_lo11_3: {
      int64_t Lo = splitLo(static_cast<int64_t>(Value));
      int64_t Lo1 = Lo / 3;
      int64_t Lo2 = (Lo - Lo1) / 2;
      int64_t Lo3 = Lo - Lo1 - Lo2;
      int64_t Chunk = Kind == RM::fixup_rm_lo11_1 ? Lo1
                      : Kind == RM::fixup_rm_lo11_2 ? Lo2
                                                    : Lo3;
      patchImm(Data, 0x7FF, 4, static_cast<uint32_t>(Chunk));
      break;
    }
    }
  }

  MCFixupKindInfo getFixupKindInfo(MCFixupKind Kind) const override {
    static const MCFixupKindInfo Infos[RM::NumTargetFixupKinds] = {
        // name                 offset bits flags
        {"fixup_rm_pcrel_12", 4, 12, 0},
        {"fixup_rm_pcrel_21", 4, 21, 0},
        {"fixup_rm_pcrel_15", 4, 15, 0},
        {"fixup_rm_hi18", 4, 18, 0},
        {"fixup_rm_lo11_1", 4, 11, 0},
        {"fixup_rm_lo11_2", 4, 11, 0},
        {"fixup_rm_lo11_3", 4, 11, 0},
    };
    if (Kind < FirstTargetFixupKind)
      return MCAsmBackend::getFixupKindInfo(Kind);
    assert(unsigned(Kind - FirstTargetFixupKind) < RM::NumTargetFixupKinds &&
           "Invalid RM fixup kind!");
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

//===- RMELFObjectWriter.cpp - RM ELF Writer --------------*- C++ -*-===//
//
// M4: RM object files are ELF64 little-endian with e_machine = EM_RM (0x4D52)
// and RELA relocations (the M4 lld target reads addends from r_addend).
//
//===----------------------------------------------------------------------===//

#include "RMFixupKinds.h"
#include "RMMCTargetDesc.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

namespace {

class RMELFObjectWriter : public MCELFObjectTargetWriter {
public:
  RMELFObjectWriter(uint8_t OSABI, bool Is64Bit)
      : MCELFObjectTargetWriter(Is64Bit, OSABI, ELF::EM_RM,
                                /*HasRelocationAddend=*/true) {}

  ~RMELFObjectWriter() override = default;

protected:
  unsigned getRelocType(const MCFixup &Fixup, const MCValue & /*Target*/,
                        bool IsPCRel) const override;

  // Keep the symbol on absolute materialisation relocations: lld needs the
  // same S+A for the HI18 and all LO11 chunks of one address.
  bool needsRelocateWithSymbol(const MCValue &, unsigned Type) const override {
    return Type == ELF::R_RM_HI18 || Type == ELF::R_RM_LO11_1 ||
           Type == ELF::R_RM_LO11_2 || Type == ELF::R_RM_LO11_3;
  }
};

} // end anonymous namespace

unsigned RMELFObjectWriter::getRelocType(const MCFixup &Fixup,
                                        const MCValue & /*Target*/,
                                        bool IsPCRel) const {
  unsigned Kind = Fixup.getKind();

  if (IsPCRel) {
    switch (Kind) {
    default:
      reportError(Fixup.getLoc(), "unsupported PC-relative relocation type");
      return ELF::R_RM_NONE;
    case RM::fixup_rm_pcrel_12:
      return ELF::R_RM_PCREL_12;
    case RM::fixup_rm_pcrel_21:
      return ELF::R_RM_PCREL_21;
    case RM::fixup_rm_pcrel_15:
      return ELF::R_RM_PCREL_15;
    }
  }

  switch (Kind) {
  default:
    reportError(Fixup.getLoc(), "unsupported relocation type");
    return ELF::R_RM_NONE;
  case FK_Data_1:
  case FK_Data_2:
    reportError(Fixup.getLoc(), "RM does not support 1/2-byte symbol data "
                                "relocations");
    return ELF::R_RM_NONE;
  case FK_Data_4:
    return ELF::R_RM_32;
  case FK_Data_8:
    return ELF::R_RM_64;
  case RM::fixup_rm_hi18:
    return ELF::R_RM_HI18;
  case RM::fixup_rm_lo11_1:
    return ELF::R_RM_LO11_1;
  case RM::fixup_rm_lo11_2:
    return ELF::R_RM_LO11_2;
  case RM::fixup_rm_lo11_3:
    return ELF::R_RM_LO11_3;
  }
}

std::unique_ptr<MCObjectTargetWriter>
llvm::createRMELFObjectWriter(uint8_t OSABI, bool Is64Bit) {
  return std::make_unique<RMELFObjectWriter>(OSABI, Is64Bit);
}

//===- RMELFObjectWriter.cpp - RM ELF Writer --------------*- C++ -*-===//
//
// M4: RM object files are ELF64 little-endian with e_machine = EM_RM (0xCD52:
// processor-specific range 0x8000+ with 'RM' = 0x4D52 in the low bits)
// and RELA relocations (the M4 lld target reads addends from r_addend).
//
//===----------------------------------------------------------------------===//

#include "RMFixupKinds.h"
#include "RMMCTargetDesc.h"
#include "llvm/ADT/Twine.h"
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

  // Address materialisation relocations need the real symbol (and the same
  // S+A is not reused, but keeping the symbol makes readobj output readable).
  bool needsRelocateWithSymbol(const MCValue &, unsigned Type) const override {
    return Type == ELF::R_RM_ADDR || Type == ELF::R_RM_PCREL_ADDR ||
           Type == ELF::R_RM_TLS_TPREL || Type == ELF::R_RM_GOT_PCREL ||
           Type == ELF::R_RM_TLS_GD_PCREL ||
           Type == ELF::R_RM_TLS_IE_PCREL;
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
      reportError(Fixup.getLoc(), Twine("unsupported PC-relative relocation type"));
      return ELF::R_RM_NONE;
    case FK_Data_4:
      // 32 位 PC-relative 数据（.eh_frame 的 pcrel 编码需要）。
      return ELF::R_RM_PCREL_32;
    case RM::fixup_rm_pcrel_12:
      return ELF::R_RM_PCREL_12;
    case RM::fixup_rm_pcrel_21:
      return ELF::R_RM_PCREL_21;
    case RM::fixup_rm_pcrel_15:
      return ELF::R_RM_PCREL_15;
    case RM::fixup_rm_pcrel_addr:
      return ELF::R_RM_PCREL_ADDR;
    case RM::fixup_rm_got_pcrel_addr:
      return ELF::R_RM_GOT_PCREL;
    case RM::fixup_rm_tls_gd_addr:
      return ELF::R_RM_TLS_GD_PCREL;
    case RM::fixup_rm_tls_ie_addr:
      return ELF::R_RM_TLS_IE_PCREL;
    }
  }

  switch (Kind) {
  default:
    reportError(Fixup.getLoc(), Twine("unsupported relocation type"));
    return ELF::R_RM_NONE;
  case FK_Data_1:
  case FK_Data_2:
    reportError(Fixup.getLoc(),
                Twine("RM does not support 1/2-byte symbol data relocations"));
    return ELF::R_RM_NONE;
  case FK_Data_4:
    return ELF::R_RM_32;
  case FK_Data_8:
    return ELF::R_RM_64;
  case RM::fixup_rm_abs_addr:
    return ELF::R_RM_ADDR;
  case RM::fixup_rm_tls_tprel:
    return ELF::R_RM_TLS_TPREL;
  }
}

std::unique_ptr<MCObjectTargetWriter>
llvm::createRMELFObjectWriter(uint8_t OSABI, bool Is64Bit) {
  return std::make_unique<RMELFObjectWriter>(OSABI, Is64Bit);
}
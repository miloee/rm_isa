//===-- RMELFObjectWriter.cpp - RM ELF Writer -----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/RMBaseInfo.h"
#include "MCTargetDesc/RMFixupKinds.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

namespace {

class RMELFObjectWriter : public MCELFObjectTargetWriter {
public:
  explicit RMELFObjectWriter(uint8_t OSABI);

  ~RMELFObjectWriter() override = default;

protected:
  unsigned getRelocType(const MCFixup &, const MCValue &,
                        bool IsPCRel) const override;
  bool needsRelocateWithSymbol(const MCValue &, unsigned Type) const override;
};

} // end anonymous namespace

RMELFObjectWriter::RMELFObjectWriter(uint8_t OSABI)
    : MCELFObjectTargetWriter(/*Is64Bit_=*/false, OSABI, ELF::EM_RM,
                              /*HasRelocationAddend_=*/true) {}

unsigned RMELFObjectWriter::getRelocType(const MCFixup &Fixup,
                                            const MCValue &, bool) const {
  unsigned Type;
  unsigned Kind = static_cast<unsigned>(Fixup.getKind());
  switch (Kind) {
  case RM::FIXUP_RM_21:
    Type = ELF::R_RM_21;
    break;
  case RM::FIXUP_RM_21_F:
    Type = ELF::R_RM_21_F;
    break;
  case RM::FIXUP_RM_25:
    Type = ELF::R_RM_25;
    break;
  case RM::FIXUP_RM_32:
  case FK_Data_4:
    Type = ELF::R_RM_32;
    break;
  case RM::FIXUP_RM_HI16:
    Type = ELF::R_RM_HI16;
    break;
  case RM::FIXUP_RM_LO16:
    Type = ELF::R_RM_LO16;
    break;
  case RM::FIXUP_RM_NONE:
    Type = ELF::R_RM_NONE;
    break;

  default:
    llvm_unreachable("Invalid fixup kind!");
  }
  return Type;
}

bool RMELFObjectWriter::needsRelocateWithSymbol(const MCValue &,
                                                   unsigned Type) const {
  switch (Type) {
  case ELF::R_RM_21:
  case ELF::R_RM_21_F:
  case ELF::R_RM_25:
  case ELF::R_RM_32:
  case ELF::R_RM_HI16:
    return true;
  default:
    return false;
  }
}

std::unique_ptr<MCObjectTargetWriter>
llvm::createRMELFObjectWriter(uint8_t OSABI) {
  return std::make_unique<RMELFObjectWriter>(OSABI);
}

//===- RMELFObjectWriter.cpp - RM ELF Writer --------------*- C++ -*-===//

#include "RMMCTargetDesc.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCValue.h"

using namespace llvm;

// ELF e_machine。RM 是自定义机器，当前用一个占位值（ELF 用户自定义区间），
// 后续 M4 做 ELF/链接器时再固定正式编号。
static constexpr unsigned EM_RM = 0x4D52;

namespace {

class RMELFObjectWriter : public MCELFObjectTargetWriter {
public:
  RMELFObjectWriter(uint8_t OSABI, bool Is64Bit)
      : MCELFObjectTargetWriter(Is64Bit, OSABI, EM_RM,
                                /*HasRelocationAddend=*/false) {}

protected:
  unsigned getRelocType(const MCFixup & /*Fixup*/, const MCValue & /*Target*/,
                        bool /*IsPCRel*/) const override {
    // M4 之前不产生重定位。
    return 0;
  }
};

} // end anonymous namespace

std::unique_ptr<MCObjectTargetWriter>
llvm::createRMELFObjectWriter(uint8_t OSABI, bool Is64Bit) {
  return std::make_unique<RMELFObjectWriter>(OSABI, Is64Bit);
}

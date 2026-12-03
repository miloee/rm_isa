//===- RM.cpp -------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// RM (RISC-V MILO) is a custom 64-bit-register/32-bit-encoding ISA; this file
// implements the minimal lld ELF target needed to link static RM executables.
//
// Relocation model (see llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def and
// llvm/lib/Target/RM/MCTargetDesc/RMFixupKinds.h):
//
//   R_RM_PCREL_12/21/15  PC-relative control transfers (disp or disp/4)
//   R_RM_32 / R_RM_64    absolute data words
//   R_RM_HI18            lu12i imm18 = (S + A + 2048) >> 12
//   R_RM_LO11_1/2/3      the three addi chunks of lo = (S + A) - (hi << 12)
//
// Only static linking is supported; there is no GOT/PLT/TLS/dynamic loader.
//
//===----------------------------------------------------------------------===//

#include "InputFiles.h"
#include "Symbols.h"
#include "Target.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/Support/Endian.h"

using namespace llvm;
using namespace llvm::object;
using namespace llvm::support::endian;
using namespace llvm::ELF;
using namespace lld;
using namespace lld::elf;

namespace {
class RM final : public TargetInfo {
public:
  RM(Ctx &ctx) : TargetInfo(ctx) {}

  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override;
};
} // namespace

RelExpr RM::getRelExpr(RelType type, const Symbol &s,
                       const uint8_t *loc) const {
  switch (type) {
  case R_RM_NONE:
    return R_NONE;
  case R_RM_PCREL_12:
  case R_RM_PCREL_21:
  case R_RM_PCREL_15:
    return R_PC;
  case R_RM_32:
  case R_RM_64:
  case R_RM_HI18:
  case R_RM_LO11_1:
  case R_RM_LO11_2:
  case R_RM_LO11_3:
    return R_ABS;
  default:
    Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
             << ") against symbol " << &s;
    return R_NONE;
  }
}

// Split value into the lu12i page part and the residual that the three addi
// chunks encode:  hi = (V + 2048) >> 12, lo = V - (hi << 12) in [-2048, 2047].
static void splitAbs(int64_t v, int64_t &hi, int64_t &lo) {
  hi = (v + 2048) >> 12;
  lo = v - (hi << 12);
}

static void splitLo(int64_t lo, int64_t &lo1, int64_t &lo2, int64_t &lo3) {
  lo1 = lo / 3;
  lo2 = (lo - lo1) / 2;
  lo3 = lo - lo1 - lo2;
}

void RM::relocate(uint8_t *loc, const Relocation &rel, uint64_t val) const {
  switch (rel.type) {
  case R_RM_PCREL_12: {
    checkAlignment(ctx, loc, val, 4, rel);
    int64_t disp = static_cast<int64_t>(val) >> 2;
    checkInt(ctx, loc, disp, 12, rel);
    uint32_t inst = read32le(loc);
    inst = (inst & ~(0xFFFu << 4)) | ((static_cast<uint32_t>(disp) & 0xFFF) << 4);
    write32le(loc, inst);
    break;
  }
  case R_RM_PCREL_21: {
    checkAlignment(ctx, loc, val, 4, rel);
    int64_t disp = static_cast<int64_t>(val) >> 2;
    checkInt(ctx, loc, disp, 21, rel);
    uint32_t inst = read32le(loc);
    inst = (inst & ~(0x1FFFFFu << 4)) |
           ((static_cast<uint32_t>(disp) & 0x1FFFFF) << 4);
    write32le(loc, inst);
    break;
  }
  case R_RM_PCREL_15: {
    int64_t disp = static_cast<int64_t>(val);
    checkInt(ctx, loc, disp, 15, rel);
    uint32_t inst = read32le(loc);
    inst = (inst & ~(0x7FFFu << 4)) |
           ((static_cast<uint32_t>(disp) & 0x7FFF) << 4);
    write32le(loc, inst);
    break;
  }
  case R_RM_32:
    checkUInt(ctx, loc, val, 32, rel);
    write32le(loc, val);
    break;
  case R_RM_64:
    write64le(loc, val);
    break;
  case R_RM_HI18: {
    int64_t hi, lo;
    splitAbs(static_cast<int64_t>(val), hi, lo);
    checkInt(ctx, loc, hi, 18, rel);
    uint32_t inst = read32le(loc);
    inst = (inst & ~(0x3FFFFu << 4)) |
           ((static_cast<uint32_t>(hi) & 0x3FFFF) << 4);
    write32le(loc, inst);
    break;
  }
  case R_RM_LO11_1:
  case R_RM_LO11_2:
  case R_RM_LO11_3: {
    int64_t hi, lo, lo1, lo2, lo3;
    splitAbs(static_cast<int64_t>(val), hi, lo);
    splitLo(lo, lo1, lo2, lo3);
    int64_t chunk = rel.type == R_RM_LO11_1 ? lo1
                    : rel.type == R_RM_LO11_2 ? lo2
                                              : lo3;
    checkInt(ctx, loc, chunk, 11, rel);
    uint32_t inst = read32le(loc);
    inst = (inst & ~(0x7FFu << 4)) |
           ((static_cast<uint32_t>(chunk) & 0x7FF) << 4);
    write32le(loc, inst);
    break;
  }
  default:
    llvm_unreachable("unknown relocation");
  }
}

void elf::setRMTargetInfo(Ctx &ctx) { ctx.target.reset(new RM(ctx)); }

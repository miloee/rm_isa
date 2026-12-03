//===- RM.cpp -------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// RM (RISC-V MILO) is a custom ISA with 64-bit registers and 32-bit
// fixed-length instructions.  This file implements the minimal lld ELF target
// needed to link static RM executables.
//
// Relocation model (see llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def and
// llvm/lib/Target/RM/MCTargetDesc/RMFixupKinds.h):
//
//   R_RM_PCREL_12/21/15  PC-relative control transfers (disp or disp/4)
//   R_RM_32 / R_RM_64    absolute data words
//   R_RM_ADDR            lu12i + 3 x addi absolute address materialisation
//   R_RM_PCREL_ADDR      auipc + 3 x addi PC-relative address materialisation
//
// The address relocations patch a fixed 16-byte sequence:
//   first instruction imm18 = hi = (V + 2048) >> 12
//   following addi imm11    = lo1/lo2/lo3 of lo = V - (hi << 12)
// with V = S + A (R_RM_ADDR) or V = S + A - P (R_RM_PCREL_ADDR).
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
  case R_RM_PCREL_32:
  case R_RM_PCREL_ADDR:
    return R_PC;
  case R_RM_32:
  case R_RM_64:
  case R_RM_ADDR:
    return R_ABS;
  default:
    Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
             << ") against symbol " << &s;
    return R_NONE;
  }
}

static void patchImm(uint8_t *Loc, uint32_t Mask, uint32_t Value) {
  uint32_t Inst = read32le(Loc);
  Inst = (Inst & ~(Mask << 4)) | ((Value & Mask) << 4);
  write32le(Loc, Inst);
}

void RM::relocate(uint8_t *loc, const Relocation &rel, uint64_t val) const {
  switch (rel.type) {
  case R_RM_PCREL_12: {
    checkAlignment(ctx, loc, val, 4, rel);
    int64_t disp = static_cast<int64_t>(val) >> 2;
    checkInt(ctx, loc, disp, 12, rel);
    patchImm(loc, 0xFFF, static_cast<uint32_t>(disp));
    break;
  }
  case R_RM_PCREL_21: {
    checkAlignment(ctx, loc, val, 4, rel);
    int64_t disp = static_cast<int64_t>(val) >> 2;
    checkInt(ctx, loc, disp, 21, rel);
    patchImm(loc, 0x1FFFFF, static_cast<uint32_t>(disp));
    break;
  }
  case R_RM_PCREL_15: {
    int64_t disp = static_cast<int64_t>(val);
    checkInt(ctx, loc, disp, 15, rel);
    patchImm(loc, 0x7FFF, static_cast<uint32_t>(disp));
    break;
  }
  case R_RM_PCREL_32:
    // .eh_frame 等数据里的 32 位 PC-relative 值
    checkInt(ctx, loc, static_cast<int64_t>(val), 32, rel);
    write32le(loc, static_cast<uint32_t>(val));
    break;
  case R_RM_32:
    checkUInt(ctx, loc, val, 32, rel);
    write32le(loc, val);
    break;
  case R_RM_64:
    write64le(loc, val);
    break;
  case R_RM_ADDR:
  case R_RM_PCREL_ADDR: {
    int64_t V = static_cast<int64_t>(val);
    int64_t Hi = (V + 2048) >> 12;
    int64_t Lo = V - (Hi << 12);
    int64_t Lo1 = Lo / 3;
    int64_t Lo2 = (Lo - Lo1) / 2;
    int64_t Lo3 = Lo - Lo1 - Lo2;
    checkInt(ctx, loc, Hi, 18, rel);
    checkInt(ctx, loc, Lo1, 11, rel);
    checkInt(ctx, loc, Lo2, 11, rel);
    checkInt(ctx, loc, Lo3, 11, rel);
    patchImm(loc, 0x3FFFF, static_cast<uint32_t>(Hi));
    patchImm(loc + 4, 0x7FF, static_cast<uint32_t>(Lo1));
    patchImm(loc + 8, 0x7FF, static_cast<uint32_t>(Lo2));
    patchImm(loc + 12, 0x7FF, static_cast<uint32_t>(Lo3));
    break;
  }
  default:
    llvm_unreachable("unknown relocation");
  }
}

void elf::setRMTargetInfo(Ctx &ctx) { ctx.target.reset(new RM(ctx)); }

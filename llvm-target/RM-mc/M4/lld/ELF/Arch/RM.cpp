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
//   R_RM_ADDR            lu12i + 2 x addi absolute address materialisation
//   R_RM_PCREL_ADDR      auipc + addi PC-relative address materialisation (2 insns)
//
// The address relocations patch a fixed 12-byte sequence:
//   first instruction imm18 = hi = (V + 2048) >> 12
//   following addi imm11    = lo1/lo2 of lo = V - (hi << 12) in [-2048, 2047]
// with V = S + A (R_RM_ADDR) or V = S + A - P (R_RM_PCREL_ADDR).  lo == 2047
// (the only residual two 11-bit signed addends cannot form) is emitted as
// addi 1023 + bseti rd, rd, 10 (see RMAsmBackend::patchAddrSeq).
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
  RM(Ctx &ctx) : TargetInfo(ctx) {
    // 动态链接用的重定位类型。RM 没有 GOT 头（writeGotHeader 用默认空实现），
    // 所以只需要在这里登记 dynamic 段里要写的类型。
    pltRel = R_RM_JUMP_SLOT;
    relativeRel = R_RM_RELATIVE;
    iRelativeRel = R_RM_IRELATIVE;
    symbolicRel = R_RM_64;
  }

  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override;
  int64_t getImplicitAddend(const uint8_t *buf, RelType type) const override;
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
  case R_RM_TLS_TPREL:
    // TP 相对偏移：val = getTlsTpOffset(sym) + A，可能是负数。
    return R_TPREL;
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
  case R_RM_RELATIVE:
  case R_RM_GLOB_DAT:
  case R_RM_JUMP_SLOT:
  case R_RM_IRELATIVE:
    // 动态重定位都是 64 位绝对地址（B + A / S / (B + A)()）。
    write64le(loc, val);
    break;
  case R_RM_PCREL_ADDR: {
    // auipc 的语义是 pc + sext(imm18) << 11；hi 取 (V + 1024) >> 11 之后
    // lo 必然落在 [-1024, 1023]，一条 11 位 addi 就够（地址物化两条指令）。
    int64_t V = static_cast<int64_t>(val);
    int64_t Hi = (V + 1024) >> 11;
    int64_t Lo = V - (Hi << 11);
    checkInt(ctx, loc, Hi, 18, rel);
    patchImm(loc, 0x3FFFF, static_cast<uint32_t>(Hi));
    checkInt(ctx, loc, Lo, 11, rel);
    patchImm(loc + 4, 0x7FF, static_cast<uint32_t>(Lo));
    break;
  }
  case R_RM_ADDR:
  case R_RM_TLS_TPREL: {
    // TLS_TPREL 和绝对地址一样是"有符号 32 位量"，用同一套 lu12i+2xaddi 拆分。
    int64_t V = static_cast<int64_t>(val);
    int64_t Hi = (V + 2048) >> 12;
    int64_t Lo = V - (Hi << 12);
    checkInt(ctx, loc, Hi, 18, rel);
    patchImm(loc, 0x3FFFF, static_cast<uint32_t>(Hi));
    if (Lo == 2047) {
      // 1023 + 1024 does not fit the 11-bit addi immediate; bseti rd, rd, 10
      // sets bit 10 of (hi << 12) + 1023, which is exactly +1024 more.
      constexpr uint32_t BSETI_FUNCT8 = 0x36;
      patchImm(loc + 4, 0x7FF, 1023);
      uint32_t Rd = (read32le(loc + 8) >> 26) & 0x3F;
      write32le(loc + 8, (Rd << 26) | (Rd << 20) | (10u << 14) |
                             (BSETI_FUNCT8 << 6));
      break;
    }
    int64_t Lo1 = Lo / 2;
    int64_t Lo2 = Lo - Lo1;
    checkInt(ctx, loc, Lo1, 11, rel);
    checkInt(ctx, loc, Lo2, 11, rel);
    patchImm(loc + 4, 0x7FF, static_cast<uint32_t>(Lo1));
    patchImm(loc + 8, 0x7FF, static_cast<uint32_t>(Lo2));
    break;
  }
  default:
    llvm_unreachable("unknown relocation");
  }
}

// 动态重定位的加数：RELATIVE / IRELATIVE 读出现场值，JUMP_SLOT 没有隐含加数。
int64_t RM::getImplicitAddend(const uint8_t *buf, RelType type) const {
  switch (type) {
  case R_RM_NONE:
    return 0;
  case R_RM_RELATIVE:
  case R_RM_IRELATIVE:
    return read64le(buf);
  case R_RM_GLOB_DAT:
  case R_RM_JUMP_SLOT:
    return 0;
  case R_RM_64:
  case R_RM_ADDR:
  case R_RM_PCREL_ADDR:
  case R_RM_TLS_TPREL:
    return read64le(buf);
  case R_RM_32:
  case R_RM_PCREL_32:
    return SignExtend64<32>(read32le(buf));
  case R_RM_PCREL_12:
  case R_RM_PCREL_21:
  case R_RM_PCREL_15:
    return 0;
  default:
    InternalErr(ctx, buf) << "cannot read addend for relocation " << type;
    return 0;
  }
}

void elf::setRMTargetInfo(Ctx &ctx) { ctx.target.reset(new RM(ctx)); }

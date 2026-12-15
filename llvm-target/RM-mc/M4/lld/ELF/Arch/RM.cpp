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
#include "RelocScan.h"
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
  // ELF e_flags（docs/RM-ABI-v1.md §7）：
  //   bits 0-7 = ABI 主版本 1
  //   bit  8   = 入口保证 r63 == 0（crt/_start 执行 lu12i r63, 0；内核清寄存器）
  //   bit  9   = 使用硬件浮点（统一寄存器文件，恒为 1）
  // 内核/加载器可据此拒绝不兼容的二进制；e_flags == 0 的旧产物视为 ABI v0。
  uint32_t calcEFlags() const override { return 0x301; }

  RM(Ctx &ctx) : TargetInfo(ctx) {
    // 动态链接用的重定位类型。RM 没有 GOT 头（writeGotHeader 用默认空实现），
    // 所以只需要在这里登记 dynamic 段里要写的类型。
    pltRel = R_RM_JUMP_SLOT;
    relativeRel = R_RM_RELATIVE;
    iRelativeRel = R_RM_IRELATIVE;
    symbolicRel = R_RM_64;
    // GOT 槽里放的是符号地址：可抢占符号用 GLOB_DAT 动态重定位，本地符号
    // 由 lld 用 RELATIVE/symbolicRel 直接填。
    gotRel = R_RM_GLOB_DAT;
    tlsModuleIndexRel = R_RM_TLS_DTPMOD64;
    tlsOffsetRel = R_RM_TLS_DTPREL64;
    // IE 的 GOT 槽里放的是 TP 相对偏移（静态链接由 lld 写常量 / 共享库由
    // ldso 的 REL_TPOFF 动态重定位填）。
    tlsGotRel = R_RM_TLS_TPREL;

    // PLT 项：auipc + addi + ld + jalr（4 条 = 16 字节）。
    // musl 的 ldso 不做懒绑定（加载时一次性解析全部 PLT 重定位），所以
    // 不需要 PLT 头；pltHeaderSize = 0。
    pltEntrySize = 16;
    ipltEntrySize = 16;
    pltHeaderSize = 0;
  }

  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override;
  int64_t getImplicitAddend(const uint8_t *buf, RelType type) const override;
  RelType getDynRel(RelType type) const override {
    return type == symbolicRel ? type : static_cast<RelType>(R_RM_NONE);
  }
  void writePltHeader(uint8_t *buf) const override {}
  void writePlt(uint8_t *buf, const Symbol &sym,
                uint64_t pltEntryAddr) const override;
  template <class ELFT, class RelTy>
  void scanSectionImpl(InputSectionBase &, Relocs<RelTy>, unsigned shard);
  void scanSection(InputSectionBase &, unsigned shard) override;
};
} // namespace

RelExpr RM::getRelExpr(RelType type, const Symbol &s,
                       const uint8_t *loc) const {
  switch (type) {
  case R_RM_NONE:
    return R_NONE;
  case R_RM_PCREL_12:
  case R_RM_PCREL_15:
  case R_RM_PCREL_32:
  case R_RM_PCREL_ADDR:
    return R_PC;
  case R_RM_PCREL_21:
    // JAL（直接调用）。给 R_PLT_PC 后：可抢占符号在共享链接里自动生成 PLT 项，
    // 非可抢占符号由 lld 的 fromPlt() 折回普通 PC 相对直调。
    return R_PLT_PC;
  case R_RM_GOT_PCREL:
    // GOT 槽地址（PC 相对）：val = GOT(sym) + A - P。
    return R_GOT_PC;
  case R_RM_32:
  case R_RM_64:
  case R_RM_ADDR:
  case R_RM_RELATIVE:
  case R_RM_GLOB_DAT:
  case R_RM_JUMP_SLOT:
  case R_RM_IRELATIVE:
  case R_RM_TLS_DTPMOD64:
  case R_RM_TLS_DTPREL64:
    return R_ABS;
  case R_RM_TLS_TPREL:
    // TP 相对偏移：val = getTlsTpOffset(sym) + A，可能是负数。
    return R_TPREL;
  case R_RM_TLS_GD_PCREL:
    // TLS GD 的 GOT 槽对地址（PC 相对）。scanSection 会改写为 R_TLSGD_PC。
    return R_TLSGD_PC;
  case R_RM_TLS_IE_PCREL:
    // TLS IE 的 GOT TP 偏移槽地址（PC 相对）；scanSection 走 handleTlsIe。
    return R_GOT_PC;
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
  case R_RM_TLS_DTPMOD64:
  case R_RM_TLS_DTPREL64:
    // 动态重定位都是 64 位绝对地址（B + A / S / (B + A)()）。
    // TLS DTPMOD64 / DTPREL64：静态链接时 lld 用 addConstant 把模块号 1 和
    // "TLS 段内偏移"直接写成 8 字节常量（musl 的 __tls_get_addr 用
    // dtv[modid] + offset）；共享链接时它们变成动态重定位，由 ldso 填写。
    write64le(loc, val);
    break;
  case R_RM_PCREL_ADDR:
  case R_RM_GOT_PCREL:
  case R_RM_TLS_GD_PCREL:
  case R_RM_TLS_IE_PCREL: {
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
  case R_RM_GOT_PCREL:
  case R_RM_TLS_GD_PCREL:
  case R_RM_TLS_IE_PCREL:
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

// RM 指令字编码（与 llvm-target/RM-mc/RMInstrFormats.td 对应）：
//   AUIPC: rd[31:26] subop25=1 funct3[24:22]=1 imm18[21:4] class[3:1]=4
//   ADDI : rd[31:26] rs1[25:20] bit19=0 funct4[18:15]=0 imm11[14:4] class=2
//   LD   : rd[31:26] rs1[25:20] funct4[19:16]=6 imm12[15:4](imm>>3) class=3
//   JALR : rd[31:26] subop25=1 rs1[24:19] imm15[18:4] class=6
static uint32_t encAuipc(uint32_t rd, int64_t imm18) {
  return (rd << 26) | (1u << 25) | (1u << 22) |
         ((static_cast<uint32_t>(imm18) & 0x3FFFF) << 4) | (4u << 1);
}
static uint32_t encAddi(uint32_t rd, uint32_t rs1, int64_t imm11) {
  return (rd << 26) | (rs1 << 20) |
         ((static_cast<uint32_t>(imm11) & 0x7FF) << 4) | (2u << 1);
}
static uint32_t encLd(uint32_t rd, uint32_t rs1, int64_t byteOff) {
  return (rd << 26) | (rs1 << 20) | (6u << 16) |
         ((static_cast<uint32_t>(byteOff >> 3) & 0xFFF) << 4) | (3u << 1);
}
static uint32_t encJalr(uint32_t rd, uint32_t rs1, int64_t imm15) {
  return (rd << 26) | (1u << 25) | (rs1 << 19) |
         ((static_cast<uint32_t>(imm15) & 0x7FFF) << 4) | (6u << 1);
}

// PLT 项（16 字节）：
//   auipc r7, hi        ; r7 = &got.plt[i] - P 的高位
//   addi  r7, r7, lo    ; r7 = &got.plt[i]
//   ld    r7, 0(r7)     ; r7 = 目标函数地址（ldso 加载时填好）
//   jalr  r0, r7, 0     ; 跳过去；r16 里是调用者的返回地址
// r7 是 caller-saved，PLT 项可以随便用。
void RM::writePlt(uint8_t *buf, const Symbol &sym,
                  uint64_t pltEntryAddr) const {
  int64_t off = static_cast<int64_t>(sym.getGotPltVA(ctx) - pltEntryAddr);
  int64_t hi = (off + 1024) >> 11;
  int64_t lo = off - (hi << 11);
  write32le(buf + 0, encAuipc(7, hi));
  write32le(buf + 4, encAddi(7, 7, lo));
  write32le(buf + 8, encLd(7, 7, 0));
  write32le(buf + 12, encJalr(0, 7, 0));
}

// TLS general-dynamic：R_RM_TLS_GD_PCREL 需要让 lld 为符号分配 GOT 的
// {DTPMOD64, DTPREL64} 槽对（可抢占符号生成动态重定位），这正是
// RelocScan::handleTlsGd 做的事（RISC-V/ARM/AArch64 同款）。其余重定位走
// 默认的 RelocScan::scan（getRelExpr -> process）。
template <class ELFT, class RelTy>
void RM::scanSectionImpl(InputSectionBase &sec, Relocs<RelTy> rels,
                         unsigned shard) {
  RelocScan rs(ctx, &sec, shard);
  sec.relocations.reserve(rels.size());
  for (auto it = rels.begin(); it != rels.end(); ++it) {
    RelType type = it->getType(false);
    uint32_t symIndex = it->getSymbol(false);
    Symbol &sym = sec.getFile<ELFT>()->getSymbol(symIndex);
    uint64_t offset = it->r_offset;
    if (sym.isUndefined() && symIndex != 0 &&
        rs.maybeReportUndefined(cast<Undefined>(sym), offset))
      continue;
    int64_t addend = rs.getAddend<ELFT>(*it, type);
    if (type == R_RM_TLS_GD_PCREL) {
      // R_NONE 表示不做 GD->IE/LE 松弛（和 RISC-V 一样，保持 GD 语义）。
      rs.handleTlsGd(R_TLSGD_PC, R_NONE, R_NONE, type, offset, addend, sym);
      continue;
    }
    if (type == R_RM_TLS_IE_PCREL) {
      // IE：GOT 槽放 TP 偏移。enableIeToLe=false —— 代码序列是
      // auipc+addi / ld / add tp，不能像 x86 那样把 GOT 载入松弛成直接取
      // 偏移；静态链接时 lld 往槽里写 R_TPREL 常量，共享库生成 R_TPREL 动态
      // 重定位（ldso 的 REL_TPOFF）。
      rs.handleTlsIe<false>(R_GOT_PC, type, offset, addend, sym);
      continue;
    }
    rs.scan<ELFT, RelTy>(it, type, addend);
  }
}

void RM::scanSection(InputSectionBase &sec, unsigned shard) {
  elf::scanSection1<RM, ELF64LE>(*this, sec, shard);
}

void elf::setRMTargetInfo(Ctx &ctx) { ctx.target.reset(new RM(ctx)); }

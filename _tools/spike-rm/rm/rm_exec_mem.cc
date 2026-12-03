//===- rm_exec_mem.cc - RM 访存：索引访存 + LOAD/STORE 类 ------------*- C++ -*-===//
//
// class 0 group 3：lbx/lbux/lhx/lhux/lwx/lwux/ldx 与 sbx/shx/swx/sdx
//                  地址 = rs1 + rs2（无缩放）
// class 3：lb/lbu/lh/lhu/lw/lwu/ld/ldp 与 sb/sh/sw/sd/stp
//          地址 = rs1 + imm12（解码时已按访问宽度缩放）
//          ldp/stp 访问 rd 与 rd+1 两个相邻寄存器（rd 回绕 &63）
//
// 语义对齐 RM-Tools/sim/sim.cpp（rmsim，oracle）：访存不要求对齐。
//
//===----------------------------------------------------------------------===//

#include "rm_exec_mem.h"

#include <cstdint>

#include "rm_processor.h"

namespace rm {
namespace {

inline int64_t sext(uint64_t v, unsigned bits) {
  const unsigned shift = 64 - bits;
  return static_cast<int64_t>(v << shift) >> shift;
}

}  // namespace

bool exec_mem(Processor& proc, const Insn& d) {
  if (d.group == ExecGroup::IntIndexMem) {
    const uint64_t addr = proc.reg(d.rs1) + proc.reg(d.rs2);
    switch (d.op) {
      case 0: proc.set_reg(d.rd, static_cast<uint64_t>(sext(proc.load_u8(addr), 8))); return true;
      case 1: proc.set_reg(d.rd, proc.load_u8(addr)); return true;
      case 2: proc.set_reg(d.rd, static_cast<uint64_t>(sext(proc.load_u16(addr), 16))); return true;
      case 3: proc.set_reg(d.rd, proc.load_u16(addr)); return true;
      case 4: proc.set_reg(d.rd, static_cast<uint64_t>(sext(proc.load_u32(addr), 32))); return true;
      case 5: proc.set_reg(d.rd, proc.load_u32(addr)); return true;
      case 6: proc.set_reg(d.rd, proc.load_u64(addr)); return true;
      case 7: proc.store_u8(addr, static_cast<uint8_t>(proc.reg(d.rd))); return true;
      case 8: proc.store_u16(addr, static_cast<uint16_t>(proc.reg(d.rd))); return true;
      case 9: proc.store_u32(addr, static_cast<uint32_t>(proc.reg(d.rd))); return true;
      case 10: proc.store_u64(addr, proc.reg(d.rd)); return true;
      default: return false;
    }
  }

  // class 3：LOAD/STORE（立即数已按访问宽度缩放）
  const uint64_t addr = proc.reg(d.rs1) + static_cast<uint64_t>(d.imm);
  switch (d.op) {
    case 0: proc.set_reg(d.rd, static_cast<uint64_t>(sext(proc.load_u8(addr), 8))); return true;   // lb
    case 1: proc.set_reg(d.rd, proc.load_u8(addr)); return true;                                    // lbu
    case 2: proc.set_reg(d.rd, static_cast<uint64_t>(sext(proc.load_u16(addr), 16))); return true;  // lh
    case 3: proc.set_reg(d.rd, proc.load_u16(addr)); return true;                                   // lhu
    case 4: proc.set_reg(d.rd, static_cast<uint64_t>(sext(proc.load_u32(addr), 32))); return true;  // lw
    case 5: proc.set_reg(d.rd, proc.load_u32(addr)); return true;                                   // lwu
    case 6: proc.set_reg(d.rd, proc.load_u64(addr)); return true;                                   // ld
    case 7:  // ldp：rd 与 rd+1 成对
      proc.set_reg(d.rd, proc.load_u64(addr));
      proc.set_reg((d.rd + 1) & 63, proc.load_u64(addr + 8));
      return true;
    case 8: proc.store_u8(addr, static_cast<uint8_t>(proc.reg(d.rd))); return true;    // sb
    case 9: proc.store_u16(addr, static_cast<uint16_t>(proc.reg(d.rd))); return true;  // sh
    case 10: proc.store_u32(addr, static_cast<uint32_t>(proc.reg(d.rd))); return true; // sw
    case 11: proc.store_u64(addr, proc.reg(d.rd)); return true;                        // sd
    case 12:  // stp
      proc.store_u64(addr, proc.reg(d.rd));
      proc.store_u64(addr + 8, proc.reg((d.rd + 1) & 63));
      return true;
    default:
      return false;
  }
}

}  // namespace rm

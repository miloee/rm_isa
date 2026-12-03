//===- rm_exec_atomic.cc - RM AMO / CAS ------------------------------*- C++ -*-===//
//
// class 0 group 4：
//   op 0x00-0x11：AMO（op>>1 选操作，op&1 选 .w/.d），rd = 旧值，
//                  rs2 = 参与运算的数据，rs1 = 地址；
//   op 0x12/0x13：cas.d / cas.w，rd 既是期望值又是结果，rs2 是新值。
// 语义对齐 RM-Tools/sim/sim.cpp（rmsim，oracle）。
//
//===----------------------------------------------------------------------===//

#include "rm_exec_atomic.h"

#include <cstdint>

#include "rm_processor.h"

namespace rm {

bool exec_atomic(Processor& proc, const Insn& d) {
  const uint64_t addr = proc.reg(d.rs1);
  const uint64_t data = proc.reg(d.rs2);

  if (d.op < 18) {
    const bool is_w = (d.op & 1) != 0;
    const int base = d.op >> 1;
    if (is_w) {
      const uint32_t old32 = proc.load_u32(addr);
      const uint32_t data32 = static_cast<uint32_t>(data);
      const int32_t sold = static_cast<int32_t>(old32), sdata = static_cast<int32_t>(data32);
      uint32_t n32 = 0;
      switch (base) {
        case 0: n32 = old32 + data32; break;
        case 1: n32 = data32; break;
        case 2: n32 = old32 & data32; break;
        case 3: n32 = old32 | data32; break;
        case 4: n32 = old32 ^ data32; break;
        case 5: n32 = (sold < sdata) ? old32 : data32; break;
        case 6: n32 = (sold > sdata) ? old32 : data32; break;
        case 7: n32 = (old32 < data32) ? old32 : data32; break;
        case 8: n32 = (old32 > data32) ? old32 : data32; break;
        default: return false;
      }
      proc.store_u32(addr, n32);
      proc.set_reg(d.rd, static_cast<uint64_t>(static_cast<int64_t>(sold)));
    } else {
      const uint64_t old = proc.load_u64(addr);
      const int64_t sold = static_cast<int64_t>(old), sdata = static_cast<int64_t>(data);
      uint64_t nv = 0;
      switch (base) {
        case 0: nv = old + data; break;
        case 1: nv = data; break;
        case 2: nv = old & data; break;
        case 3: nv = old | data; break;
        case 4: nv = old ^ data; break;
        case 5: nv = (sold < sdata) ? old : data; break;
        case 6: nv = (sold > sdata) ? old : data; break;
        case 7: nv = (old < data) ? old : data; break;
        case 8: nv = (old > data) ? old : data; break;
        default: return false;
      }
      proc.store_u64(addr, nv);
      proc.set_reg(d.rd, old);
    }
    return true;
  }

  // cas.d / cas.w
  if (d.op == 0x13) {  // cas.w
    const uint32_t old32 = proc.load_u32(addr);
    const uint32_t expected32 = static_cast<uint32_t>(proc.reg(d.rd));
    if (old32 == expected32) proc.store_u32(addr, static_cast<uint32_t>(data));
    proc.set_reg(d.rd,
                 static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(old32))));
    return true;
  }
  if (d.op == 0x12) {  // cas.d
    const uint64_t old = proc.load_u64(addr);
    const uint64_t expected = proc.reg(d.rd);
    if (old == expected) proc.store_u64(addr, data);
    proc.set_reg(d.rd, old);
    return true;
  }
  return false;
}

}  // namespace rm

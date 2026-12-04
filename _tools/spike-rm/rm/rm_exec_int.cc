//===- rm_exec_int.cc - RM 整数执行：R3 整数 + I-ALU/CSEL ---------*- C++ -*-===//
//
// 覆盖 class 0 group 0/1/2（整数 ALU、位操作、一元/伪）与 class 2（I-ALU、
// csel/cmov/cseli）。语义逐条对齐 RM-Tools/sim/sim.cpp（rmsim，oracle）。
//
// 注意：RM 是 64 位寄存器语义；W 扩展指令把结果符号扩展到 64 位。
// 条件寄存器 cN = rN 的 bit0。
//
//===----------------------------------------------------------------------===//

#include "rm_exec_int.h"

#include <climits>
#include <cstdint>

#include "rm_processor.h"

namespace rm {
namespace {

inline int64_t sext(uint64_t v, unsigned bits) {
  const unsigned shift = 64 - bits;
  return static_cast<int64_t>(v << shift) >> shift;
}

}  // namespace

bool exec_int(Processor& proc, const Insn& d) {
  const uint64_t a = proc.reg(d.rs1);
  const uint64_t b = proc.reg(d.rs2);
  const int64_t sa = static_cast<int64_t>(a);
  const int64_t sb = static_cast<int64_t>(b);
  uint64_t v = 0;

  switch (d.group) {
    case ExecGroup::IntAlu:
      switch (d.op) {
        case 0x00: v = a + b; break;
        case 0x01: v = a - b; break;
        case 0x02: v = a * b; break;
        case 0x03:
          if (b == 0) v = ~0ull;
          else if (sa == INT64_MIN && sb == -1) v = static_cast<uint64_t>(INT64_MIN);
          else v = static_cast<uint64_t>(sa / sb);
          break;
        case 0x04:
          if (b == 0) v = a;
          else if (sa == INT64_MIN && sb == -1) v = 0;
          else v = static_cast<uint64_t>(sa % sb);
          break;
        case 0x05: v = (sa < sb) ? a : b; break;
        case 0x06: v = (sa > sb) ? a : b; break;
        case 0x07: v = a << (b & 63); break;
        case 0x08: v = a >> (b & 63); break;
        case 0x09: v = static_cast<uint64_t>(sa >> (b & 63)); break;
        case 0x0a: v = a & b; break;
        case 0x0b: v = a | b; break;
        case 0x0c: v = a ^ b; break;
        case 0x0d: v = ~(a | b); break;
        case 0x0e: v = (sa < sb) ? 1 : 0; break;
        case 0x0f: v = (a < b) ? 1 : 0; break;
        // RV64-W 扩展（group0 op 0x10-0x19）
        case 0x10: v = static_cast<uint64_t>(sext(a + b, 32)); break;
        case 0x11: v = static_cast<uint64_t>(sext(a - b, 32)); break;
        case 0x12:
          v = static_cast<uint64_t>(sext(static_cast<uint32_t>(a) << (b & 31), 32));
          break;
        case 0x13:
          v = static_cast<uint64_t>(sext(static_cast<uint32_t>(a) >> (b & 31), 32));
          break;
        case 0x14:
          v = static_cast<uint64_t>(sext(
              static_cast<uint32_t>(static_cast<int32_t>(a) >> (b & 31)), 32));
          break;
        case 0x15: v = static_cast<uint64_t>(sext(a * b, 32)); break;
        case 0x16: {
          const int32_t x = static_cast<int32_t>(a), y = static_cast<int32_t>(b);
          if (y == 0) v = ~0ull;
          else if (x == INT32_MIN && y == -1)
            v = static_cast<uint64_t>(static_cast<int64_t>(INT32_MIN));
          else v = static_cast<uint64_t>(static_cast<int64_t>(x / y));
          break;
        }
        case 0x17: {
          const uint32_t x = static_cast<uint32_t>(a), y = static_cast<uint32_t>(b);
          v = static_cast<uint64_t>(sext((y == 0) ? 0xffffffffu : x / y, 32));
          break;
        }
        case 0x18: {
          const int32_t x = static_cast<int32_t>(a), y = static_cast<int32_t>(b);
          int32_t r = 0;
          if (y == 0) r = x;
          else if (x == INT32_MIN && y == -1) r = 0;
          else r = x % y;
          v = static_cast<uint64_t>(static_cast<int64_t>(r));
          break;
        }
        case 0x19: {
          const uint32_t x = static_cast<uint32_t>(a), y = static_cast<uint32_t>(b);
          v = static_cast<uint64_t>(sext((y == 0) ? x : x % y, 32));
          break;
        }
        // mulh 家族 + minu/maxu
        case 0x1a:
          v = static_cast<uint64_t>((static_cast<__int128>(sa) * sb) >> 64);
          break;
        case 0x1b:
          v = static_cast<uint64_t>((static_cast<__int128>(sa) *
                                     static_cast<__int128>(b)) >> 64);
          break;
        case 0x1c:
          v = static_cast<uint64_t>((static_cast<unsigned __int128>(a) * b) >> 64);
          break;
        case 0x1d: v = (a < b) ? a : b; break;
        case 0x1e: v = (a > b) ? a : b; break;
        default: return false;
      }
      proc.set_reg(d.rd, v);
      return true;

    case ExecGroup::IntBit:
      switch (d.op) {
        case 0x00: v = (a == 0) ? 64 : static_cast<uint64_t>(__builtin_clzll(a)); break;
        case 0x01: v = (a == 0) ? 64 : static_cast<uint64_t>(__builtin_ctzll(a)); break;
        case 0x02: v = static_cast<uint64_t>(__builtin_popcountll(a)); break;
        case 0x03: v = __builtin_bswap64(a); break;
        case 0x04:
          v = ((a & 0xffff) << 48) | (((a >> 16) & 0xffff) << 32) |
              (((a >> 32) & 0xffff) << 16) | ((a >> 48) & 0xffff);
          break;
        case 0x05: {
          const uint64_t sh = b & 63;
          v = (sh == 0) ? a : (a << sh) | (a >> (64 - sh));
          break;
        }
        case 0x06: {
          const uint64_t sh = b & 63;
          v = (sh == 0) ? a : (a >> sh) | (a << (64 - sh));
          break;
        }
        case 0x07: v = a & ~b; break;
        case 0x08: v = a | ~b; break;
        case 0x09: v = ~(a ^ b); break;
        case 0x0a: v = static_cast<uint64_t>(sext(a & 0xff, 8)); break;
        case 0x0b: v = static_cast<uint64_t>(sext(a & 0xffff, 16)); break;
        case 0x0c: v = a & 0xff; break;
        case 0x0d: v = a & 0xffff; break;
        case 0x0e: {
          uint64_t x = a, r = 0;
          for (int i = 0; i < 8; ++i) {
            r |= ((x & 0xff) ? 0xffull : 0) << (8 * i);
            x >>= 8;
          }
          v = r;
          break;
        }
        case 0x0f: v = ((a & 0xffff) << 16) | (b & 0xffff); break;  // pack
        case 0x10: v = ((a & 0xff) << 8) | (b & 0xff); break;       // packh
        case 0x11: v = a & ~(1ull << (b & 63)); break;              // bclr
        case 0x12: v = a & ~(1ull << (d.rs2 & 63)); break;          // bclri
        case 0x13: v = a ^ (1ull << (b & 63)); break;               // binv
        case 0x14: v = a ^ (1ull << (d.rs2 & 63)); break;           // binvi
        case 0x15: v = a | (1ull << (b & 63)); break;               // bset
        case 0x16: v = a | (1ull << (d.rs2 & 63)); break;           // bseti
        case 0x17: v = (a >> (b & 63)) & 1; break;                  // bext
        case 0x18: v = (a >> (d.rs2 & 63)) & 1; break;              // bexti
        default: return false;
      }
      proc.set_reg(d.rd, v);
      return true;

    case ExecGroup::IntUnary:
      switch (d.op) {
        case 0: proc.set_reg(d.rd, a); return true;              // mv
        case 1: proc.set_reg(d.rd, static_cast<uint64_t>(-sa)); return true;  // neg
        case 2: proc.set_reg(d.rd, ~a); return true;             // not
        case 3: proc.set_reg(d.rd, (sa < 0) ? 1 : 0); return true;   // sltz
        case 4: proc.set_reg(d.rd, (sa > 0) ? 1 : 0); return true;   // sgtz
        case 5: proc.set_reg(d.rd, (a == 0) ? 1 : 0); return true;   // seqz
        case 6: proc.set_reg(d.rd, (a != 0) ? 1 : 0); return true;   // snez
        case 7: proc.set_reg(d.rd, (b == 0) ? ~0ull : a / b); return true;  // divu
        case 8: proc.set_reg(d.rd, (b == 0) ? a : a % b); return true;      // remu
        default: return false;
      }

    case ExecGroup::IAlu: {
      const int64_t imm = d.imm;
      switch (d.op) {
        case 0: v = a + static_cast<uint64_t>(imm); break;                    // addi
        case 1: v = static_cast<uint64_t>(sext(a + static_cast<uint64_t>(imm), 32)); break; // addiw
        case 7: v = a << (static_cast<uint64_t>(imm) & 63); break;            // slli
        case 8: v = a >> (static_cast<uint64_t>(imm) & 63); break;            // srli
        case 9:
          v = static_cast<uint64_t>(static_cast<int64_t>(a) >>
                                    (static_cast<uint64_t>(imm) & 63));       // srai
          break;
        case 0xa: v = a & static_cast<uint64_t>(imm); break;                  // andi
        case 0xb: v = a | static_cast<uint64_t>(imm); break;                  // ori
        case 0xc: v = a ^ static_cast<uint64_t>(imm); break;                  // xori
        case 0xe: v = (static_cast<int64_t>(a) < imm) ? 1 : 0; break;         // slti
        case 0xf: v = (a < static_cast<uint64_t>(imm)) ? 1 : 0; break;        // sltiu
        default: return false;
      }
      proc.set_reg(d.rd, v);
      return true;
    }

    case ExecGroup::Csel: {
      const bool cond = (proc.reg(d.cond) & 1) != 0;
      if (d.op == 0) {  // csel：cond ? rs1 : rs2
        proc.set_reg(d.rd, cond ? a : proc.reg(d.rs2));
        return true;
      }
      if (d.op == 1) {  // cmov：cond ? rs1 : rd（条件不成立时不写）
        if (cond) proc.set_reg(d.rd, a);
        return true;
      }
      if (d.op == 2) {  // cseli：cond ? rs1 : imm7
        proc.set_reg(d.rd, cond ? a : static_cast<uint64_t>(d.imm));
        return true;
      }
      return false;
    }

    default:
      return false;
  }
}

}  // namespace rm

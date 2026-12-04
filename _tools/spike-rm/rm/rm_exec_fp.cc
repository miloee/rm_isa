//===- rm_exec_fp.cc - RM FP 执行：算术/FMA/比较/转换/fclass --------*- C++ -*-===//
//
// class 1（R3 FP）。统一寄存器堆里 FP 值就是寄存器位型的低位：
// f64 用满 64 位，f32 低 32 位，f16/bf16 低 16 位，fp8 低 8 位；写回时高位清零。
// 窄格式（h/bf/fp8）的运算语义：先精确展开成 double，在 double 上算，
// 再由 rm_float 软件舍入回窄格式（与 RM-Tools/sim/sim.cpp 逐位一致）。
//
// FMA 是 RM 的两地址累加形式：rd = rd ± rs1*rs2（fnma/fnms 再取负）。
//
//===----------------------------------------------------------------------===//

#include "rm_exec_fp.h"

#include <cmath>
#include <cstdint>

#include "rm_float.h"
#include "rm_processor.h"

namespace rm {
namespace {

inline double get_fp(Processor& proc, unsigned idx, uint8_t fmt) {
  return fp_decode(proc.reg(idx) & fp_mask(fmt), fmt);
}

inline void set_fp(Processor& proc, unsigned idx, uint8_t fmt, double value) {
  proc.set_reg(idx, fp_encode(value, fmt) & fp_mask(fmt));
}

}  // namespace

bool exec_fp(Processor& proc, const Insn& d) {
  const uint8_t fmt = d.fmt;

  switch (d.group) {
    case ExecGroup::FpArith: {
      // fsgnj / fsgnjn / fsgnjx：按 RM 约定用 rs1 的符号注入 rs2 的尾数
      if (d.op >= 0x10 && d.op <= 0x12) {
        const int nb = fp_bits(fmt);
        const uint64_t mask = fp_mask(fmt);
        const int sp = nb - 1;
        const uint64_t ra = proc.reg(d.rs1) & mask, rb = proc.reg(d.rs2) & mask;
        const uint64_t sgn_a = (ra >> sp) & 1, sgn_b = (rb >> sp) & 1;
        const uint64_t sgn = (d.op == 0x10) ? sgn_a
                           : (d.op == 0x11) ? (sgn_a ^ 1)
                                            : (sgn_a ^ sgn_b);
        proc.set_reg(d.rd, (rb & (mask ^ (1ull << sp))) | (sgn << sp));
        return true;
      }

      const double a = get_fp(proc, d.rs1, fmt);
      const double b = get_fp(proc, d.rs2, fmt);
      double v = 0;
      switch (d.op) {
        case 0: v = a + b; break;
        case 1: v = a - b; break;
        case 2: v = a * b; break;
        case 3: v = a / b; break;
        case 5: v = (std::isnan(a) || std::isnan(b)) ? NAN : std::fmin(a, b); break;
        case 6: v = (std::isnan(a) || std::isnan(b)) ? NAN : std::fmax(a, b); break;
        case 0x13: v = std::sqrt(a); break;
        default: return false;
      }
      set_fp(proc, d.rd, fmt, v);
      return true;
    }

    case ExecGroup::FpFma: {
      const double acc0 = get_fp(proc, d.rd, fmt);
      const double x = get_fp(proc, d.rs1, fmt);
      const double y = get_fp(proc, d.rs2, fmt);
      double acc;
      switch (d.op) {
        case 0: acc = acc0 + x * y; break;      // fma
        case 1: acc = acc0 - x * y; break;      // fms
        case 2: acc = -(acc0 + x * y); break;   // fnma
        case 3: acc = -(acc0 - x * y); break;   // fnms
        default: return false;
      }
      set_fp(proc, d.rd, fmt, acc);
      return true;
    }

    case ExecGroup::FpCmp: {
      if (d.op < 3) {  // feq/flt/fle：结果写通用寄存器 0/1
        const double a = get_fp(proc, d.rs1, fmt);
        const double b = get_fp(proc, d.rs2, fmt);
        uint64_t res = 0;
        switch (d.op) {
          case 0: res = (a == b) ? 1 : 0; break;
          case 1: res = (a < b) ? 1 : 0; break;
          case 2: res = (a <= b) ? 1 : 0; break;
          default: return false;
        }
        proc.set_reg(d.rd, res);
        return true;
      }

      if (d.op >= 8 && d.op < 24) {  // FP -> 整数：op = 8 + fmt*4 + kind
        const int q = d.op - 8, f = q / 4, kind = q % 4;
        const double x = get_fp(proc, d.rs1, f);
        const double k2p31 = 2147483648.0, k2p32 = 4294967296.0;
        const double k2p63 = 9223372036854775808.0, k2p64 = 18446744073709551616.0;
        uint64_t res = 0;
        switch (kind) {
          case 0:  // w：符号扩展 32 位
            if (std::isnan(x)) res = 0x7fffffffull;
            else if (x <= -k2p31)
              res = static_cast<uint64_t>(static_cast<int64_t>(INT32_MIN));
            else if (x >= k2p31) res = 0x7fffffffull;
            else
              res = static_cast<uint64_t>(
                  static_cast<int64_t>(static_cast<int32_t>(std::trunc(x))));
            break;
          case 1: {  // wu：32 位结果，按 32 位符号扩展到 64 位（手册 §2.4）
            uint32_t r32;
            if (std::isnan(x)) r32 = 0xffffffffu;
            else if (x <= 0.0) r32 = 0;
            else if (x >= k2p32) r32 = 0xffffffffu;
            else r32 = static_cast<uint32_t>(std::trunc(x));
            res = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(r32)));
            break;
          }
          case 2:  // l
            if (std::isnan(x)) res = static_cast<uint64_t>(INT64_MAX);
            else if (x <= -k2p63) res = static_cast<uint64_t>(INT64_MIN);
            else if (x >= k2p63) res = static_cast<uint64_t>(INT64_MAX);
            else res = static_cast<uint64_t>(static_cast<int64_t>(std::trunc(x)));
            break;
          default:  // lu
            if (std::isnan(x)) res = ~0ull;
            else if (x <= 0.0) res = 0;
            else if (x >= k2p64) res = ~0ull;
            else res = static_cast<uint64_t>(std::trunc(x));
            break;
        }
        proc.set_reg(d.rd, res);
        return true;
      }
      return false;
    }

    case ExecGroup::FpCvt: {
      if (d.op < 42) {  // fp <-> fp 转换：op = 6*src + dst'
        const int src = d.op / 6, dd = d.op % 6;
        const int dst = (dd < src) ? dd : dd + 1;
        const double v = get_fp(proc, d.rs1, static_cast<uint8_t>(src));
        set_fp(proc, d.rd, static_cast<uint8_t>(dst), v);
        return true;
      }
      if (d.op < 46) {  // fclass：op = 42 + fmt
        const uint8_t f = static_cast<uint8_t>(d.op - 42);
        proc.set_reg(d.rd, fp_classify(proc.reg(d.rs1) & fp_mask(f), f));
        return true;
      }
      // 整数 -> FP：op = 48 + fmt*4 + kind
      const int q = d.op - 48, f = q / 4, kind = q % 4;
      const uint64_t raw = proc.reg(d.rs1);
      double x;
      switch (kind) {
        case 0: x = static_cast<double>(static_cast<int64_t>(static_cast<int32_t>(raw))); break;
        case 1: x = static_cast<double>(static_cast<uint64_t>(static_cast<uint32_t>(raw))); break;
        case 2: x = static_cast<double>(static_cast<int64_t>(raw)); break;
        default: x = static_cast<double>(raw); break;
      }
      set_fp(proc, d.rd, static_cast<uint8_t>(f), x);
      return true;
    }

    default:
      return false;
  }
}

}  // namespace rm

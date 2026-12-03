//===- rm_float.h - RM FP 窄格式位型编解码 / fclass -------*- C++ -*-===//
//
// RM 支持 s/d/h/bf 四种 FP 格式的算术，fp8（e4m3/e5m2/ue5m3）只参与
// fp<->fp 量化/反量化转换。语义与 RM-Tools/sim/sim.cpp（oracle）逐位一致：
// 窄格式先精确展开成 double，运算在 double 上做，再由软件舍入回窄格式
// （就近到偶数；e4m3 无 Inf、饱和到最大有限值；ue5m3 无符号）。
//
//===----------------------------------------------------------------------===//
#ifndef RM_RM_FLOAT_H
#define RM_RM_FLOAT_H

#include <cstdint>

#include "rm_insn.h"  // FpFmt 格式编号

namespace rm {

struct FpLayout {
  int ebits;
  int mbits;
  bool hasSign;
  bool hasInf;  // false = e4m3（无 Inf，指数全 1 且尾数全 1 表示 NaN）
  bool e4m3;
};

const char* fp_name(uint8_t fmt);
int fp_bits(uint8_t fmt);
uint64_t fp_mask(uint8_t fmt);
FpLayout fp_layout(uint8_t fmt);

// 窄格式位型 -> double；s/d 走硬件转换，保证位精确。
double fp_decode(uint64_t bits, uint8_t fmt);

// double -> 窄格式位型（就近到偶数舍入）。
uint64_t fp_encode(double value, uint8_t fmt);

// RISC-V fclass 语义的 10 位掩码。
uint64_t fp_classify(uint64_t raw, uint8_t fmt);

}  // namespace rm

#endif  // RM_RM_FLOAT_H

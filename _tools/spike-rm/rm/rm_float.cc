//===- rm_float.cc - RM FP 窄格式位型编解码 / fclass -------*- C++ -*-===//
// 语义与 RM-Tools/sim/sim.cpp 的 decodeFpBits/encodeFpBits/fpClassify
// 逐位一致（rmsim 是行为 oracle）。
//===----------------------------------------------------------------------===//

#include "rm_float.h"

#include <cmath>
#include <cstring>

namespace rm {

const char* fp_name(uint8_t fmt) {
  static const char* const kNames[] = {"s", "d", "h", "bf", "e4m3", "e5m2", "ue5m3"};
  return (fmt < 7) ? kNames[fmt] : "?";
}

int fp_bits(uint8_t fmt) {
  switch (fmt) {
    case static_cast<uint8_t>(FpFmt::S): return 32;
    case static_cast<uint8_t>(FpFmt::D): return 64;
    case static_cast<uint8_t>(FpFmt::H): return 16;
    case static_cast<uint8_t>(FpFmt::BF): return 16;
    default: return 8;  // e4m3 / e5m2 / ue5m3
  }
}

uint64_t fp_mask(uint8_t fmt) {
  const int n = fp_bits(fmt);
  return (n >= 64) ? ~0ull : ((1ull << n) - 1);
}

FpLayout fp_layout(uint8_t fmt) {
  switch (fmt) {
    case static_cast<uint8_t>(FpFmt::S): return {8, 23, true, true, false};
    case static_cast<uint8_t>(FpFmt::D): return {11, 52, true, true, false};
    case static_cast<uint8_t>(FpFmt::H): return {5, 10, true, true, false};
    case static_cast<uint8_t>(FpFmt::BF): return {8, 7, true, true, false};
    case static_cast<uint8_t>(FpFmt::E4M3): return {4, 3, true, false, true};
    case static_cast<uint8_t>(FpFmt::E5M2): return {5, 2, true, true, false};
    default: return {5, 3, false, true, false};  // ue5m3：无符号
  }
}

double fp_decode(uint64_t bits, uint8_t fmt) {
  if (fmt == static_cast<uint8_t>(FpFmt::S)) {
    uint32_t b = static_cast<uint32_t>(bits);
    float f;
    std::memcpy(&f, &b, 4);
    return static_cast<double>(f);
  }
  if (fmt == static_cast<uint8_t>(FpFmt::D)) {
    double v;
    std::memcpy(&v, &bits, 8);
    return v;
  }
  const FpLayout L = fp_layout(fmt);
  const int total = (L.hasSign ? 1 : 0) + L.ebits + L.mbits;
  bits &= ((1ull << total) - 1);
  const bool sign = L.hasSign && (((bits >> (L.ebits + L.mbits)) & 1) != 0);
  const uint64_t mfield = bits & ((1ull << L.mbits) - 1);
  const unsigned efield = static_cast<unsigned>((bits >> L.mbits) & ((1u << L.ebits) - 1));
  const int bias = (1 << (L.ebits - 1)) - 1;
  const int allOnes = (1 << L.ebits) - 1;
  if (efield == static_cast<unsigned>(allOnes)) {
    if (L.hasInf) {
      if (mfield == 0) return sign ? -INFINITY : INFINITY;
      return NAN;
    }
    if (mfield == ((1ull << L.mbits) - 1)) return NAN;  // e4m3 NaN
  }
  double val;
  if (efield == 0)
    val = std::ldexp(static_cast<double>(mfield), 1 - bias - L.mbits);
  else
    val = std::ldexp(static_cast<double>((1ull << L.mbits) + mfield),
                     static_cast<int>(efield) - bias - L.mbits);
  return sign ? -val : val;
}

uint64_t fp_encode(double v, uint8_t fmt) {
  if (fmt == static_cast<uint8_t>(FpFmt::S)) {
    float f = static_cast<float>(v);
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
  }
  if (fmt == static_cast<uint8_t>(FpFmt::D)) {
    uint64_t b;
    std::memcpy(&b, &v, 8);
    return b;
  }
  const FpLayout L = fp_layout(fmt);
  const int signpos = L.ebits + L.mbits;
  const uint64_t sign = (L.hasSign && std::signbit(v)) ? 1ull : 0ull;
  double av = std::fabs(v);
  if (!L.hasSign && v < 0.0) av = 0.0;  // ue5m3：负值饱和到最小正值
  const int bias = (1 << (L.ebits - 1)) - 1;
  const int allOnes = (1 << L.ebits) - 1;
  const int maxNormalField = L.hasInf ? (allOnes - 1) : allOnes;
  const int maxNormalExp = maxNormalField - bias;
  const int minNormalExp = 1 - bias;
  const uint64_t maxMant = (1ull << L.mbits) - 1;
  auto pack = [&](uint64_t s, int ef, uint64_t mf) -> uint64_t {
    return (s << signpos) | (static_cast<uint64_t>(ef) << L.mbits) | mf;
  };
  if (std::isnan(v)) {
    if (!L.hasInf) return pack(sign, allOnes, maxMant);        // e4m3 NaN
    return pack(sign, allOnes, 1ull << (L.mbits - 1));         // quiet NaN
  }
  if (std::isinf(av)) {
    if (L.hasInf) return pack(sign, allOnes, 0);
    return pack(sign, maxNormalField, maxMant - 1);            // e4m3 饱和
  }
  if (av == 0.0) return pack(sign, 0, 0);
  int e = 0;
  std::frexp(av, &e);
  const int exp = e - 1;  // av = 1.xxx * 2^exp
  if (exp < minNormalExp) {  // 次正规 / 舍入到最小正规
    const double scaled = std::ldexp(av, L.mbits - minNormalExp);
    const double rr = std::nearbyint(scaled);
    const uint64_t mant = static_cast<uint64_t>(rr);
    if (mant >= (1ull << L.mbits)) return pack(sign, 1, 0);
    return pack(sign, 0, mant);
  }
  if (exp > maxNormalExp) {
    if (L.hasInf) return pack(sign, allOnes, 0);
    return pack(sign, maxNormalField, maxMant - 1);
  }
  const double scaled = std::ldexp(av, L.mbits - exp);
  const double rr = std::nearbyint(scaled);
  uint64_t mant = static_cast<uint64_t>(rr);
  int ef = exp + bias;
  if (mant == (1ull << (L.mbits + 1))) {
    mant >>= 1;
    ++ef;
  }
  if (ef > maxNormalField) {
    if (L.hasInf) return pack(sign, allOnes, 0);
    return pack(sign, maxNormalField, maxMant - 1);
  }
  uint64_t mf = mant - (1ull << L.mbits);
  if (!L.hasInf && ef == allOnes && mf == maxMant) mf = maxMant - 1;  // 避开 NaN 位型
  return pack(sign, ef, mf);
}

uint64_t fp_classify(uint64_t raw, uint8_t fmt) {
  const FpLayout L = fp_layout(fmt);
  const int total = (L.hasSign ? 1 : 0) + L.ebits + L.mbits;
  raw &= ((1ull << total) - 1);
  const bool sign = L.hasSign && (((raw >> (L.ebits + L.mbits)) & 1) != 0);
  const uint64_t mf = raw & ((1ull << L.mbits) - 1);
  const unsigned ef = static_cast<unsigned>((raw >> L.mbits) & ((1u << L.ebits) - 1));
  const int allOnes = (1 << L.ebits) - 1;
  if (L.hasInf && ef == static_cast<unsigned>(allOnes)) {
    if (mf == 0) return sign ? (1ull << 0) : (1ull << 7);
    const bool quiet = ((mf >> (L.mbits - 1)) & 1) != 0;
    return quiet ? (1ull << 9) : (1ull << 8);
  }
  if (!L.hasInf && ef == static_cast<unsigned>(allOnes) && mf == ((1ull << L.mbits) - 1))
    return 1ull << 9;  // e4m3 NaN
  if (ef == 0 && mf == 0) return sign ? (1ull << 3) : (1ull << 4);
  if (ef == 0) return sign ? (1ull << 2) : (1ull << 5);
  return sign ? (1ull << 1) : (1ull << 6);
}

}  // namespace rm

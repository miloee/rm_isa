//===- sim.cpp - RM functional simulator --------------------*- C++ -*-===//
// 高性能功能模拟器（替代 JS 版 iss.cjs）。
// 目标：跑 RM 裸机程序/基准，并为后续 MMU/特权级/Linux 用户态留接口。
//
// 用法：
//   rmsim --image prog.bin [--out-addr HEX] [--max-steps N] [--entry HEX]
//         [--trace] [--stats]
//
// 约定（与现有 rmcc/汇编器一致）：
//   - 内存 1MB 扁平面（0x0 起），image 文件加载到 0；
//   - 寄存器 r0..r63、f0..f63；
//   - ecall 停机，退出码 = r21（r21 & 0xff）；
//   - --out-addr 指向的程序输出缓冲区在停机后打印到 stdout（NUL 结尾）。
//
//===----------------------------------------------------------------------===//

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <chrono>

namespace {

constexpr size_t kMemSize = 0x100000;  // 1MB（后续做成可配置 + MMU）
constexpr int kMaxStepsDefault = 2000000000;

struct Sim {
  uint64_t r[64] = {};

  // 统一寄存器文件：FP 就是 r[] 的位模式视图（标量/FP 共用 64 个架构寄存器）
  inline double getF64(int i) const { double d; std::memcpy(&d, &r[i], 8); return d; }
  inline void setF64(int i, double d) { std::memcpy(&r[i], &d, 8); }
  inline double getF32(int i) const {
    uint32_t b = static_cast<uint32_t>(r[i]);
    float f; std::memcpy(&f, &b, 4);
    return static_cast<double>(f);
  }
  inline void setF32(int i, double d) {
    float f = static_cast<float>(d);
    uint32_t b; std::memcpy(&b, &f, 4);
    r[i] = b;  // 写零扩展：高 32 位清零
  }
  std::vector<uint8_t> mem;
  uint64_t csr[4096] = {};   // 0x300 mstatus, 0x305 mtvec, 0x341 mepc, 0x342 mcause
  bool syscallMode = false;
  uint64_t brk = 0x80000;
  int trapCount = 0;
  uint64_t pc = 0;
  uint64_t steps = 0;
  bool halt = false;
  int exitCode = 0;

  Sim() : mem(kMemSize, 0) {}

  inline void checkMem(uint64_t addr, unsigned n) const {
    if (addr + n > kMemSize) {
      std::fprintf(stderr, "rmsim: bad memory access addr=0x%llx size=%u\n",
                   (unsigned long long)addr, n);
      std::exit(3);
    }
  }
  inline uint64_t load64(uint64_t addr) const {
    checkMem(addr, 8);
    uint64_t v;
    std::memcpy(&v, mem.data() + addr, 8);
    return v;
  }
  inline void store64(uint64_t addr, uint64_t v) {
    checkMem(addr, 8);
    std::memcpy(mem.data() + addr, &v, 8);
  }
  inline uint32_t load32(uint64_t addr) const {
    checkMem(addr, 4);
    uint32_t v;
    std::memcpy(&v, mem.data() + addr, 4);
    return v;
  }
  inline void store32(uint64_t addr, uint32_t v) {
    checkMem(addr, 4);
    std::memcpy(mem.data() + addr, &v, 4);
  }
  inline uint16_t load16(uint64_t addr) const {
    checkMem(addr, 2);
    uint16_t v;
    std::memcpy(&v, mem.data() + addr, 2);
    return v;
  }
  inline void store16(uint64_t addr, uint16_t v) {
    checkMem(addr, 2);
    std::memcpy(mem.data() + addr, &v, 2);
  }
  inline uint8_t load8(uint64_t addr) const {
    checkMem(addr, 1);
    return mem[addr];
  }
  inline void store8(uint64_t addr, uint8_t v) {
    checkMem(addr, 1);
    mem[addr] = v;
  }
};

inline int64_t sext(uint64_t v, unsigned bits) {
  const unsigned shift = 64 - bits;
  return static_cast<int64_t>(v << shift) >> shift;
}

void trap(Sim &s, uint64_t pc, uint64_t cause);   // 前置声明

[[noreturn]] void fatal(const char *msg, uint64_t pc) {
  std::fprintf(stderr, "rmsim: %s (pc=0x%llx)\n", msg,
               static_cast<unsigned long long>(pc));
  std::exit(2);
}

// 进入 trap：写 mepc/mcause；若设置了 mtvec 则跳过去，否则报错退出。
void trap(Sim &s, uint64_t pc, uint64_t cause) {
  s.csr[0x341] = pc;
  s.csr[0x342] = cause;
  if (s.csr[0x305] != 0) {
    s.pc = s.csr[0x305];
    ++s.trapCount;
    return;
  }
  std::fprintf(stderr, "rmsim: trap cause=%llu at pc=0x%llx (no mtvec)\n",
               (unsigned long long)cause, (unsigned long long)pc);
  std::exit(3);
}

// 执行一条指令；返回 false 表示停机。
bool execute(Sim &s) {
  const uint64_t pc = s.pc;
  if (pc + 4 > kMemSize) fatal("pc out of range", pc);
  const uint32_t w = s.load32(pc);
  const uint32_t major = w & 0x7f;
  const uint32_t funct = (w >> 7) & 0x7f;
  const uint32_t rs2 = (w >> 14) & 0x3f;
  const uint32_t rs1 = (w >> 20) & 0x3f;
  const uint32_t rd = (w >> 26) & 0x3f;
  const int64_t imm12 = sext((w >> 8) & 0xfff, 12);
  const uint64_t a = s.r[rs1];
  const uint64_t b = s.r[rs2];
  s.pc = pc + 4;
  ++s.steps;
  switch (major) {
  case 0x00: {  // 整数 ALU
    const int64_t sa = static_cast<int64_t>(a), sb = static_cast<int64_t>(b);
    uint64_t v = 0;
    switch (funct) {
    case 0x00: v = a + b; break;
    case 0x01: v = a - b; break;
    case 0x02: v = a & b; break;
    case 0x03: v = a | b; break;
    case 0x04: v = a ^ b; break;
    case 0x05: v = ~(a | b); break;
    case 0x06: v = a << (b & 63); break;
    case 0x07: v = a >> (b & 63); break;
    case 0x08: v = static_cast<uint64_t>(sa >> (b & 63)); break;
    case 0x09: v = (sa < sb) ? 1 : 0; break;
    case 0x0a: v = (a < b) ? 1 : 0; break;
    case 0x0b: v = a * b; break;
    case 0x0c: v = static_cast<uint64_t>((__int128)sa * sb >> 64); break;
    case 0x0d: v = static_cast<uint64_t>(((unsigned __int128)a * b) >> 64); break;
    case 0x0e: v = static_cast<uint64_t>((__int128)sa * static_cast<__int128>(b) >> 64); break;
    case 0x0f: v = sb == 0 ? ~0ull : static_cast<uint64_t>(sa / sb); break;
    case 0x10: v = b == 0 ? ~0ull : a / b; break;
    case 0x11: v = sb == 0 ? a : static_cast<uint64_t>(sa % sb); break;
    case 0x12: v = b == 0 ? a : a % b; break;
    case 0x13: v = static_cast<uint64_t>(sext(a + b, 32)); break;
    case 0x14: v = static_cast<uint64_t>(sext(a - b, 32)); break;
    case 0x15: v = static_cast<uint64_t>(sext((uint32_t)a << (b & 31), 32)); break;
    case 0x16: v = static_cast<uint64_t>(sext((uint32_t)a >> (b & 31), 32)); break;
    case 0x17: v = static_cast<uint64_t>(sext((uint32_t)((int32_t)a >> (b & 31)), 32)); break;
    case 0x18: v = static_cast<uint64_t>(sext((uint32_t)(a * b), 32)); break;
    case 0x19: v = (uint32_t)b == 0 ? ~0ull : static_cast<uint64_t>(sext((uint64_t)((int32_t)a / (int32_t)b), 32)); break;
    case 0x1a: v = (uint32_t)b == 0 ? ~0ull : (uint32_t)a / (uint32_t)b; break;
    case 0x1b: v = (uint32_t)b == 0 ? static_cast<uint64_t>(sext(a, 32)) : static_cast<uint64_t>(sext((uint32_t)((int32_t)a % (int32_t)b), 32)); break;
    case 0x1c: v = (uint32_t)b == 0 ? (uint32_t)a : (uint32_t)a % (uint32_t)b; break;
    case 0x1d: v = static_cast<uint64_t>(sext((uint32_t)a << ((w >> 14) & 0x3f), 32)); break;
    case 0x1e: v = (uint32_t)a >> ((w >> 14) & 0x3f); break;
    case 0x1f: v = static_cast<uint64_t>(sext((int32_t)((uint32_t)a >> ((w >> 14) & 0x3f)), 32)); break;
    default: fatal("ALU funct", pc);
    }
    s.r[rd] = v;
    break;
  }
  case 0x01: {  // 位操作/单目扩展
    uint64_t v = 0;
    switch (funct) {
    case 0x00: v = a == 0 ? 64 : __builtin_clzll(a); break;
    case 0x01: v = a == 0 ? 64 : __builtin_ctzll(a); break;
    case 0x02: v = __builtin_popcountll(a); break;
    case 0x03: v = __builtin_bswap64(a); break;
    case 0x04: v = ((a & 0xffff) << 48) | (((a >> 16) & 0xffff) << 32) | (((a >> 32) & 0xffff) << 16) | ((a >> 48) & 0xffff); break;
    case 0x05: { uint64_t sh = b & 63; v = sh == 0 ? a : (a << sh) | (a >> (64 - sh)); break; }
    case 0x06: { uint64_t sh = b & 63; v = sh == 0 ? a : (a >> sh) | (a << (64 - sh)); break; }
    case 0x07: v = a & ~b; break;
    case 0x08: v = a | ~b; break;
    case 0x09: v = ~(a ^ b); break;
    case 0x0a: v = (int64_t)a < (int64_t)b ? a : b; break;
    case 0x0b: v = (int64_t)a > (int64_t)b ? a : b; break;
    case 0x0c: v = a < b ? a : b; break;
    case 0x0d: v = a > b ? a : b; break;
    case 0x0e: v = static_cast<uint64_t>(sext(a & 0xff, 8)); break;
    case 0x0f: v = static_cast<uint64_t>(sext(a & 0xffff, 16)); break;
    case 0x10: v = a & 0xff; break;
    case 0x11: v = a & 0xffff; break;
    case 0x12: { uint64_t x = a, r = 0; for (int i = 0; i < 8; i++) { r |= ((x & 0xff) ? 0xffull : 0) << (8 * i); x >>= 8; } v = r; break; }
    case 0x13: v = ((a & 0xffff) << 16) | (b & 0xffff); break;
    case 0x14: v = ((a & 0xff) << 8) | (b & 0xff); break;
    case 0x15: v = a | (1ull << (b & 63)); break;
    case 0x16: v = a & ~(1ull << (b & 63)); break;
    case 0x17: v = a ^ (1ull << (b & 63)); break;
    case 0x18: v = (a >> (b & 63)) & 1; break;
    case 0x19: v = a | (1ull << ((w >> 14) & 0x3f)); break;
    case 0x1a: v = a & ~(1ull << ((w >> 14) & 0x3f)); break;
    case 0x1b: v = a ^ (1ull << ((w >> 14) & 0x3f)); break;
    case 0x1c: v = (a >> ((w >> 14) & 0x3f)) & 1; break;
    default: fatal("BITM funct", pc);
    }
    s.r[rd] = v;
    break;
  }
  case 0x02: {  // unary
    switch (funct) {
    case 0: s.r[rd] = a; break;
    case 1: s.r[rd] = static_cast<uint64_t>(-static_cast<int64_t>(a)); break;
    case 2: s.r[rd] = ~a; break;
    case 5: s.r[rd] = a == 0 ? 1 : 0; break;
    case 6: s.r[rd] = a != 0 ? 1 : 0; break;
    default: fatal("UNARY funct", pc);
    }
    break;
  }
  case 0x03: {  // csel/cmov
    const uint32_t cr = (funct >> 3) & 0xf;
    const bool inv = (funct >> 2) & 1;
    const uint32_t op = funct & 3;
    const bool cond = ((s.r[cr] & 1) != 0) != inv;
    if (op == 0) s.r[rd] = cond ? a : b;
    else if (op == 1) { if (cond) s.r[rd] = a; }
    else fatal("CSEL reserved", pc);
    break;
  }
  case 0x2e: case 0x2f: case 0x30: case 0x31: case 0x32: case 0x33: {
    uint64_t v = 0;
    switch (major) {
    case 0x2e: v = a + static_cast<uint64_t>(imm12); break;
    case 0x2f: v = a & static_cast<uint64_t>(imm12); break;
    case 0x30: v = a | static_cast<uint64_t>(imm12); break;
    case 0x31: v = a ^ static_cast<uint64_t>(imm12); break;
    case 0x32: v = (static_cast<int64_t>(a) < imm12) ? 1 : 0; break;
    case 0x33: v = (a < static_cast<uint64_t>(imm12)) ? 1 : 0; break;
    }
    s.r[rd] = v;
    break;
  }
  case 0x34: s.r[rd] = static_cast<uint64_t>(sext(a + static_cast<uint64_t>(imm12), 32)); break;
  case 0x52: {  // cseli
    const uint32_t imm12u = (w >> 8) & 0xfff;
    const uint32_t cr = (imm12u >> 8) & 0xf;
    const int64_t val = sext(imm12u & 0xff, 8);
    s.r[rd] = (s.r[cr] & 1) ? a : static_cast<uint64_t>(val);
    break;
  }
  case 0x35: case 0x36: case 0x37: case 0x38: case 0x39: case 0x3a: case 0x3b: {
    const uint64_t addr = a + static_cast<uint64_t>(imm12);
    uint64_t v = 0;
    switch (major) {
    case 0x35: v = static_cast<uint64_t>(sext(s.load8(addr), 8)); break;
    case 0x36: v = s.load8(addr); break;
    case 0x37: v = static_cast<uint64_t>(sext(s.load16(addr), 16)); break;
    case 0x38: v = s.load16(addr); break;
    case 0x39: v = static_cast<uint64_t>(sext(s.load32(addr), 32)); break;
    case 0x3a: v = s.load32(addr); break;
    case 0x3b: v = s.load64(addr); break;
    }
    s.r[rd] = v;
    break;
  }
  case 0x3c: case 0x3d: case 0x3e: case 0x3f: {
    const uint64_t addr = a + static_cast<uint64_t>(imm12);
    const uint64_t v = s.r[rd];
    if (major == 0x3c) s.store8(addr, static_cast<uint8_t>(v));
    else if (major == 0x3d) s.store16(addr, static_cast<uint16_t>(v));
    else if (major == 0x3e) s.store32(addr, static_cast<uint32_t>(v));
    else s.store64(addr, v);
    break;
  }
  case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: case 0x60: case 0x61: {
    const int64_t off = sext((w >> 7) & 0x1fff, 13) * 4;
    const uint64_t a = s.r[(w >> 26) & 0x3f];
    const uint64_t b = s.r[(w >> 20) & 0x3f];
    bool take = false;
    switch (major) {
    case 0x58: take = a == b; break;
    case 0x59: take = a != b; break;
    case 0x5a: take = (int64_t)a < (int64_t)b; break;
    case 0x5b: take = (int64_t)a >= (int64_t)b; break;
    case 0x5c: take = a < b; break;
    case 0x5d: take = a >= b; break;
    case 0x5e: take = (int64_t)a > (int64_t)b; break;
    case 0x5f: take = (int64_t)a <= (int64_t)b; break;
    case 0x60: take = a > b; break;
    case 0x61: take = a <= b; break;
    }
    if (take) s.pc = static_cast<uint64_t>(static_cast<int64_t>(pc) + off);
    break;
  }
  case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: {
    const int64_t off = sext((w >> 7) & 0x7ffff, 19) * 4;
    const uint64_t a = s.r[(w >> 26) & 0x3f];
    const int64_t sa = static_cast<int64_t>(a);
    bool take = false;
    switch (major) {
    case 0x62: take = a == 0; break;
    case 0x63: take = a != 0; break;
    case 0x64: take = sa < 0; break;
    case 0x65: take = sa >= 0; break;
    case 0x66: take = sa <= 0; break;
    case 0x67: take = sa > 0; break;
    }
    if (take) s.pc = static_cast<uint64_t>(static_cast<int64_t>(pc) + off);
    break;
  }
  case 0x68: s.pc = static_cast<uint64_t>(static_cast<int64_t>(pc) + sext((w >> 7) & 0x1ffffff, 25) * 4); break;
  case 0x69: s.r[16] = pc + 4; s.pc = static_cast<uint64_t>(static_cast<int64_t>(pc) + sext((w >> 7) & 0x1ffffff, 25) * 4); break;
  case 0x6a: {  // jirl rd, rs1, off
    const uint32_t rdj = rd;
    const uint64_t target = a + static_cast<uint64_t>(sext((w >> 7) & 0x1fff, 13) * 4);
    s.r[rdj] = pc + 4;
    s.pc = target;
    break;
  }
  case 0x6b: s.pc = s.r[(w >> 26) & 0x3f] + static_cast<uint64_t>(sext((w >> 7) & 0x7ffff, 19) * 4); break;
  case 0x6c: case 0x6d: {  // tbz/tbnz
    const int64_t off = sext((w >> 7) & 0x1fff, 13) * 4;
    const uint32_t bit = (w >> 20) & 0x3f;
    const uint64_t a = s.r[(w >> 26) & 0x3f];
    const bool set = (a >> bit) & 1;
    if ((major == 0x6c && !set) || (major == 0x6d && set))
      s.pc = static_cast<uint64_t>(static_cast<int64_t>(pc) + off);
    break;
  }
  case 0x6e: s.r[rd] = static_cast<uint64_t>(sext((w >> 7) & 0x7ffff, 19) << 12); break;
  case 0x6f: s.r[rd] = pc + 4 + static_cast<uint64_t>(sext((w >> 7) & 0x7ffff, 19) << 12); break;
  case 0x70: case 0x71: {
    const uint32_t sh = (w >> 8) & 3;
    const uint64_t imm = (w >> 10) & 0xffff;
    const uint64_t v = imm << (sh * 16);
    if (major == 0x70) s.r[rd] = v;
    else s.r[rd] = (s.r[rd] & ~(0xffffull << (sh * 16))) | v;
    break;
  }
  case 0x72: s.pc = s.r[16]; break;  // ret
  case 0x09: case 0x0a: {  // ldp/stp rd, imm13(base)
    const uint32_t base = (w >> 20) & 0x3f;
    const int64_t off = sext((w >> 7) & 0x1fff, 13) * 8;
    const uint64_t addr = s.r[base] + static_cast<uint64_t>(off);
    if (major == 0x09) { s.r[rd] = s.load64(addr); s.r[(rd + 1) & 63] = s.load64(addr + 8); }
    else { s.store64(addr, s.r[rd]); s.store64(addr + 8, s.r[(rd + 1) & 63]); }
    break;
  }
  case 0x0b: case 0x0c: {  // FP 算术：f32 / f64
    const uint32_t op = funct & 0xf;
    const bool is32 = major == 0x0b;
    const double a32 = is32 ? s.getF32(rs1) : s.getF64(rs1);
    const double b32 = is32 ? s.getF32(rs2) : s.getF64(rs2);
    double r = 0;
    switch (op) {
    case 0: r = a32 + b32; break;
    case 1: r = a32 - b32; break;
    case 2: r = a32 * b32; break;
    case 3: r = a32 / b32; break;
    case 4: r = (std::isnan(a32) || std::isnan(b32)) ? NAN : std::fmin(a32, b32); break;
    case 5: r = (std::isnan(a32) || std::isnan(b32)) ? NAN : std::fmax(a32, b32); break;
    case 6: r = std::signbit(a32) ? -std::fabs(b32) : std::fabs(b32); break;
    case 7: r = std::signbit(a32) ? std::fabs(b32) : -std::fabs(b32); break;
    case 8: r = (std::signbit(a32) != std::signbit(b32)) ? -std::fabs(b32) : std::fabs(b32); break;
    case 9: r = std::sqrt(a32); break;
    default: fatal("FP op", pc);
    }
    if (is32) s.setF32(rd, r); else s.setF64(rd, r);
    break;
  }
  case 0x16: {  // FP 比较
    const uint32_t fmt = (funct >> 4) & 7, op = funct & 0xf;
    if (fmt != 5 && fmt != 6) fatal("FP compare fmt", pc);
    const double a32 = fmt == 5 ? s.getF32(rs1) : s.getF64(rs1);
    const double b32 = fmt == 5 ? s.getF32(rs2) : s.getF64(rs2);
    uint64_t r = 0;
    switch (op) {
    case 0: r = a32 == b32; break;
    case 1: r = a32 < b32; break;
    case 2: r = a32 <= b32; break;
    case 3: r = !(a32 == b32); break;
    case 4: r = a32 > b32; break;
    case 5: r = a32 >= b32; break;
    default: fatal("FP cmp op", pc);
    }
    s.r[rd] = r;
    break;
  }
  case 0x18: {  // FCVT
    const uint32_t fmt = (funct >> 4) & 7, itype = (funct >> 2) & 3, dir = (funct >> 1) & 1;
    if (fmt != 5 && fmt != 6) fatal("FCVT fmt", pc);
    const bool is32 = fmt == 5;
    if (dir == 0) {  // int -> fp
      uint64_t v = s.r[rs1];
      if (itype == 0) v = static_cast<uint64_t>(sext(v, 32));
      else if (itype == 1) v = v & 0xffffffff;
      const double d = static_cast<double>(static_cast<int64_t>(v));
      if (is32) s.setF32(rd, d); else s.setF64(rd, d);
    } else {  // fp -> int
      const double a32 = is32 ? s.getF32(rs1) : s.getF64(rs1);
      int64_t v = static_cast<int64_t>(std::trunc(a32));
      if (itype == 0) v = static_cast<int64_t>(sext(static_cast<uint64_t>(v) & 0xffffffff, 32));
      else if (itype == 1) v = static_cast<int64_t>(static_cast<uint64_t>(v) & 0xffffffff);
      s.r[rd] = static_cast<uint64_t>(v);
    }
    break;
  }
  case 0x19: {  // FMV
    const uint32_t op = funct & 0x7f;
    if (op == 0) {  // fmv.x.w：统一后就是取低 32 位（按 0 扩展语义）
      s.r[rd] = static_cast<uint32_t>(s.r[rs1]);
    } else if (op == 1) {  // fmv.w.x：写低 32 位，高位清零
      s.r[rd] = static_cast<uint32_t>(s.r[rs1]);
    } else if (op == 2 || op == 3) {  // fmv.x.d / fmv.d.x：统一后即 move
      s.r[rd] = s.r[rs1];
    } else {
      fatal("FMV op", pc);
    }
    break;
  }
  case 0x07: {  // AMO
    const uint32_t op = (funct >> 1) & 0xf;
    const bool wd = funct & 1;
    const uint64_t addr = s.r[rs1];
    const uint64_t old = wd ? s.load32(addr) : s.load64(addr);
    const uint64_t data = b;
    uint64_t nv = 0;
    switch (op) {
    case 0: nv = old + data; break;
    case 1: nv = data; break;
    case 2: nv = old & data; break;
    case 3: nv = old | data; break;
    case 4: nv = old ^ data; break;
    case 5: nv = (static_cast<int64_t>(sext(old, wd ? 32 : 64)) < static_cast<int64_t>(sext(data, wd ? 32 : 64))) ? old : data; break;
    case 6: nv = (static_cast<int64_t>(sext(old, wd ? 32 : 64)) > static_cast<int64_t>(sext(data, wd ? 32 : 64))) ? old : data; break;
    case 7: nv = old < data ? old : data; break;
    case 8: nv = old > data ? old : data; break;
    default: fatal("AMO op", pc);
    }
    if (wd) s.store32(addr, static_cast<uint32_t>(nv)); else s.store64(addr, nv);
    s.r[rd] = wd ? static_cast<uint64_t>(sext(old, 32)) : old;
    break;
  }
  case 0x08: {  // CAS
    const bool wd = (funct >> 4) & 1;
    const uint64_t addr = s.r[rs1];
    const uint64_t old = wd ? s.load32(addr) : s.load64(addr);
    const uint64_t expected = s.r[rd];
    if (old == expected) { if (wd) s.store32(addr, static_cast<uint32_t>(b)); else s.store64(addr, b); }
    s.r[rd] = wd ? static_cast<uint64_t>(sext(old, 32)) : old;
    break;
  }
  case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: {  // CSR
    const uint32_t addr = (w >> 8) & 0xfff;
    const bool immForm = major >= 0x43;
    const uint64_t src = immForm ? rs1 : s.r[rs1];
    const uint64_t old = s.csr[addr];
    uint64_t nv = 0;
    if (major == 0x40 || major == 0x43) nv = src;
    else if (major == 0x41 || major == 0x44) nv = old | src;
    else nv = old & ~src;
    s.csr[addr] = nv;
    s.r[rd] = old;
    break;
  }
  case 0x04: {
    if (funct == 0 && s.syscallMode) {
      const uint64_t nr = s.r[28];
      if (nr == 64) {  // write(fd, buf, len)
        const uint64_t fd = s.r[21], buf = s.r[22], len = s.r[23];
        if (buf + len > kMemSize) { s.r[21] = static_cast<uint64_t>(-14); break; }
        if (fd == 1) std::fwrite(s.mem.data() + buf, 1, len, stdout);
        else if (fd == 2) std::fwrite(s.mem.data() + buf, 1, len, stderr);
        s.r[21] = len;
      } else if (nr == 93) {  // exit(code)
        s.halt = true;
        s.exitCode = static_cast<int>(s.r[21] & 0xff);
      } else if (nr == 214) {  // brk(addr)
        if (s.r[21] != 0) s.brk = s.r[21];
        s.r[21] = s.brk;
      } else {
        s.r[21] = static_cast<uint64_t>(-38);  // -ENOSYS
      }
      break;
    }
    if (funct == 0) { s.halt = true; s.exitCode = static_cast<int>(s.r[21] & 0xff); }
    else if (funct == 9) { s.pc = s.csr[0x341]; }  // mret
    else if (funct == 0x0a) { s.halt = true; }     // exit
    else if (funct == 3 || funct == 4 || funct == 5) { /* fence */ }
    else fatal("SYS funct", pc);
    break;
  }
  default:
    std::fprintf(stderr, "rmsim: unimplemented major 0x%x (funct 0x%x) at pc=0x%llx\n", major, funct, (unsigned long long)pc);
    std::exit(3);
  }
  return !s.halt;
}

bool loadImage(Sim &s, const char *path) {
  FILE *fp = std::fopen(path, "rb");
  if (!fp) return false;
  std::fseek(fp, 0, SEEK_END);
  long n = std::ftell(fp);
  std::fseek(fp, 0, SEEK_SET);
  if (n < 0 || static_cast<size_t>(n) > kMemSize) { std::fclose(fp); return false; }
  if (std::fread(s.mem.data(), 1, static_cast<size_t>(n), fp) != static_cast<size_t>(n)) { std::fclose(fp); return false; }
  std::fclose(fp);
  return true;
}

} // namespace

int main(int argc, char **argv) {
  const char *image = nullptr;
  const char *outAddrStr = nullptr;
  const char *entryStr = nullptr;
  long maxSteps = kMaxStepsDefault;
  bool trace = false, stats = false, dumpRegs = false, syscallMode = false;
  long traceFrom = 0, traceTo = 64;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--image" && i + 1 < argc) image = argv[++i];
    else if (a == "--out-addr" && i + 1 < argc) outAddrStr = argv[++i];
    else if (a == "--entry" && i + 1 < argc) entryStr = argv[++i];
    else if (a == "--max-steps" && i + 1 < argc) maxSteps = std::atol(argv[++i]);
    else if (a == "--trace") trace = true;
    else if (a == "--trace-from" && i + 1 < argc) traceFrom = std::atol(argv[++i]);
    else if (a == "--trace-to" && i + 1 < argc) traceTo = std::atol(argv[++i]);
    else if (a == "--stats") stats = true;
    else if (a == "--syscall") syscallMode = true;
    else if (a == "--dump-regs") dumpRegs = true;
    else { std::fprintf(stderr, "rmsim: unknown arg %s\n", argv[i]); return 1; }
  }
  if (!image) { std::fprintf(stderr, "usage: rmsim --image prog.bin [--out-addr HEX] [--max-steps N] [--entry HEX] [--trace] [--stats] [--syscall]\n"); return 1; }
  Sim s;
  if (!loadImage(s, image)) { std::fprintf(stderr, "rmsim: cannot load image %s\n", image); return 1; }
  if (entryStr) s.pc = std::strtoull(entryStr, nullptr, 16);
  s.syscallMode = syscallMode;
  const auto t0 = std::chrono::steady_clock::now();
  while (!s.halt && static_cast<long>(s.steps) < maxSteps) {
    if (!execute(s)) break;
    if (trace && static_cast<long>(s.steps) >= traceFrom && static_cast<long>(s.steps) <= traceTo) {
      const uint64_t ip = s.pc - 4;
      std::fprintf(stderr, "step %llu pc=0x%llx w=0x%x r16=0x%llx r18=0x%llx r21=0x%llx r29=0x%llx r30=0x%llx\n",
                   (unsigned long long)s.steps, (unsigned long long)ip, s.load32(ip),
                   (unsigned long long)s.r[16], (unsigned long long)s.r[18],
                   (unsigned long long)s.r[21], (unsigned long long)s.r[29], (unsigned long long)s.r[30]);
    }
  }
  const auto t1 = std::chrono::steady_clock::now();
  const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  if (outAddrStr) {
    const uint64_t addr = std::strtoull(outAddrStr, nullptr, 16);
    std::string out;
    for (size_t i = 0; addr + i < kMemSize; i++) {
      char c = static_cast<char>(s.mem[addr + i]);
      if (!c) break;
      out += c;
    }
    std::fputs(out.c_str(), stdout);
    if (!out.empty() && out.back() != '\n') std::fputc('\n', stdout);
  }
  if (dumpRegs) {
    for (int i = 0; i < 64; i++)
      if (s.r[i]) std::fprintf(stderr, "r%d=0x%llx ", i, (unsigned long long)s.r[i]);
    std::fprintf(stderr, "pc=0x%llx\n", (unsigned long long)s.pc);
  }
  if (stats) {
    std::fprintf(stderr, "steps=%llu  time=%.1fms  speed=%.1f Msteps/s  exit=%d\n",
                 (unsigned long long)s.steps, ms,
                 ms > 0 ? (s.steps / 1e6) / (ms / 1000.0) : 0.0, s.exitCode);
  }
  return s.exitCode;
}

//===- rm_decode.cc - RM v1.3.1 表驱动译码 --------------------*- C++ -*-===//
//
// 逐 class 拆字段：class = bits[3:1]，payload = bits[31:4]。
// 每个 class 一个 decode<Class>() 函数，用静态操作名表给出助记符，
// 并把汇编形式操作数填进 Insn::ops（trace/差分测试用），执行器不用它。
//
// 编码来源：docs/RM-编码规范-v1.md (v1.3.1，含附录 A/B 的编号修正)；
// 行为对齐 RM-Tools/sim/sim.cpp 的 decodeInsn()（oracle）。
//
//===----------------------------------------------------------------------===//

#include "rm_decode.h"

#include <cstdio>
#include <cstring>

#include "rm_float.h"

namespace rm {
namespace {

// 6 位符号扩展
inline int64_t sext(uint64_t v, unsigned bits) {
  const unsigned shift = 64 - bits;
  return static_cast<int64_t>(v << shift) >> shift;
}

inline Operand reg(int64_t v) { return Operand{kReg, v}; }
inline Operand imm(int64_t v) { return Operand{kImm, v}; }
inline Operand cond(int64_t v) { return Operand{kCond, v}; }

// class 0 group 0：funct8 = group3<<5 | op5，op 0x00-0x1E 连续
const char* const kIntAlu[] = {
    "add",   "sub",   "mul",   "div",   "rem",   "min",   "max",   "sll",
    "srl",   "sra",   "and",   "or",    "xor",   "nor",   "slt",   "sltu",
    "addw",  "subw",  "sllw",  "srlw",  "sraw",  "mulw",  "divw",  "divuw",
    "remw",  "remuw", "mulh",  "mulhsu","mulhu", "minu",  "maxu",
};
constexpr int kNumIntAlu = sizeof(kIntAlu) / sizeof(kIntAlu[0]);

// class 0 group 1：位操作 op 0x00-0x0E
const char* const kBitops[] = {"clz",   "ctz",   "cpop",  "rev8", "rev16",
                               "rol",   "ror",   "andn",  "orn",  "xnor",
                               "sext.b","sext.h","zext.b","zext.h","orc.b"};
constexpr int kNumBitops = sizeof(kBitops) / sizeof(kBitops[0]);

// class 0 group 1：扩展位操作 op 0x0F-0x18（B 扩展子集）
const char* const kBitopsExt[] = {"pack",  "packh", "bclr",  "bclri", "binv",
                                  "binvi", "bset",  "bseti", "bext",  "bexti"};
constexpr int kNumBitopsExt = sizeof(kBitopsExt) / sizeof(kBitopsExt[0]);

// class 0 group 2：一元/伪 + divu/remu（附录 B.2）
const char* const kUnary[] = {"mv",  "neg", "not",  "sltz", "sgtz",
                              "seqz","snez","divu", "remu"};
constexpr int kNumUnary = sizeof(kUnary) / sizeof(kUnary[0]);

// class 0 group 3：索引访存
const char* const kIndexMem[] = {"lbx", "lbux", "lhx", "lhux", "lwx", "lwux",
                                 "ldx", "sbx", "shx", "swx",  "sdx"};
constexpr int kNumIndexMem = sizeof(kIndexMem) / sizeof(kIndexMem[0]);

// class 0 group 4：AMO 基名（op>>1）+ CAS
const char* const kAmo[] = {"amoadd", "amoswap", "amoand", "amoor",  "amoxor",
                            "amomin", "amomax",  "amominu","amomaxu"};
constexpr int kNumAmo = sizeof(kAmo) / sizeof(kAmo[0]);

// class 1 group 0：FP 算术
const char* const kFpArith[] = {"fadd", "fsub", "fmul", "fdiv"};
const char* const kFpMinMax[] = {"fmin", "fmax"};
const char* const kFpSgnj[] = {"fsgnj", "fsgnjn", "fsgnjx"};

// class 1 group 1：FMA
const char* const kFpFma[] = {"fmadd", "fmsub", "fnmadd", "fnmsub"};

// class 1 group 2：FP 比较
const char* const kFpCmp[] = {"feq", "flt", "fle"};

// 整数↔FP 转换的整数种类（w/wu/l/lu）
const char* const kIntKind[] = {"w", "wu", "l", "lu"};

// class 2 subop 0：I-ALU funct4
const char* const kIalu[] = {"addi", "addiw", nullptr, nullptr, nullptr,
                             nullptr, nullptr, "slli", "srli", "srai",
                             "andi", "ori", "xori", nullptr, "slti", "sltiu"};

// class 3：load/store 名（load 0-7，store 8-12）
const char* const kLoadNames[] = {"lb", "lbu", "lh", "lhu", "lw", "lwu", "ld", "ldp"};
const char* const kStoreNames[] = {"sb", "sh", "sw", "sd", "stp"};

// class 4 subop 0：CSR funct3
const char* const kCsrNames[] = {"csrrw", "csrrwi", "csrrs",
                                 "csrrsi", "csrrc", "csrrci"};
// class 4 subop 1：SYS/T-U funct3
const char* const kSysUpperNames[] = {"lu12i", "auipc", "sys"};
// SYS 操作号（imm18）
const char* const kSysNames[] = {"ecall", "ebreak", "wfi",   "fence",
                                 "fence.i", "pause", "rdcycle", "rdtime"};

// class 5：BRANCH
const char* const kBrCond[] = {"beq", "bne", "blt", "bge", "bltu", "bgeu"};
const char* const kBrZero[] = {"beqz", "bnez", "bltz", "bgez", "blez", "bgtz"};

// 逐类的译码函数
bool decodeR3Int(uint32_t w, Insn& d);
bool decodeR3Fp(uint32_t w, Insn& d);
bool decodeAluCsel(uint32_t w, Insn& d);
bool decodeLoadStore(uint32_t w, Insn& d);
bool decodeSystem(uint32_t w, Insn& d);
bool decodeBranch(uint32_t w, Insn& d);
bool decodeJalJalr(uint32_t w, Insn& d);

//===----------------------------------------------------------------------===//
// class 0：R3 整数（funct8 = group3<<5 | op5，flags2 保留必须为 0）
//===----------------------------------------------------------------------===//
bool decodeR3Int(uint32_t w, Insn& d) {
  const uint32_t funct = (w >> 6) & 0xff;
  d.sub = static_cast<uint8_t>(funct >> 5);
  d.op = static_cast<uint8_t>(funct & 0x1f);

  switch (d.sub) {
    case 0:  // 整数 ALU（统一编号 + W 扩展 + mulh 家族，0x00-0x1E）
      if (d.op >= kNumIntAlu) return false;
      d.group = ExecGroup::IntAlu;
      d.mn = kIntAlu[d.op];
      d.nops = 3;
      d.ops[0] = reg(d.rd);
      d.ops[1] = reg(d.rs1);
      d.ops[2] = reg(d.rs2);
      return true;

    case 1:  // 位操作
      if (d.op < kNumBitops) {
        const bool three = (d.op >= 5 && d.op <= 9);  // rol/ror/andn/orn/xnor
        d.group = ExecGroup::IntBit;
        d.mn = kBitops[d.op];
        d.nops = static_cast<uint8_t>(three ? 3 : 2);
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        if (three) d.ops[2] = reg(d.rs2);
        return true;
      }
      if (d.op < kNumBitops + kNumBitopsExt) {
        const int x = d.op - kNumBitops;
        const bool immForm = (x == 3 || x == 5 || x == 7 || x == 9);  // *i 形式
        d.group = ExecGroup::IntBit;
        d.mn = kBitopsExt[x];
        d.nops = 3;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        d.ops[2] = immForm ? imm(static_cast<int64_t>(d.rs2)) : reg(d.rs2);
        return true;
      }
      return false;

    case 2:  // 一元/伪 + divu/remu
      if (d.op >= kNumUnary) return false;
      d.group = ExecGroup::IntUnary;
      d.mn = kUnary[d.op];
      if (d.op == 7 || d.op == 8) {  // divu / remu 三寄存器
        d.nops = 3;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        d.ops[2] = reg(d.rs2);
      } else {
        d.nops = 2;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
      }
      return true;

    case 3:  // 索引访存
      if (d.op >= kNumIndexMem) return false;
      d.group = ExecGroup::IntIndexMem;
      d.mn = kIndexMem[d.op];
      d.nops = 3;
      d.ops[0] = reg(d.rd);
      d.ops[1] = reg(d.rs1);
      d.ops[2] = reg(d.rs2);
      return true;

    case 4:  // AMO / CAS
      if (d.op < 2 * kNumAmo) {
        static char gAmoName[2][16];
        const char* base = kAmo[d.op >> 1];
        std::snprintf(gAmoName[0], sizeof(gAmoName[0]), "%s.%s", base,
                      (d.op & 1) ? "w" : "d");
        d.group = ExecGroup::Atomic;
        d.mn = gAmoName[0];
      } else if (d.op == 0x12 || d.op == 0x13) {
        d.group = ExecGroup::Atomic;
        d.mn = (d.op & 1) ? "cas.w" : "cas.d";
      } else {
        return false;
      }
      // 汇编顺序：rd（旧值/期望值）, rs2（数据/新值）, (rs1 地址)
      d.nops = 3;
      d.ops[0] = reg(d.rd);
      d.ops[1] = reg(d.rs2);
      d.ops[2] = reg(d.rs1);
      return true;

    default:  // group 5-7 预留
      return false;
  }
}

//===----------------------------------------------------------------------===//
// class 1：R3 FP（funct8 = group2<<6 | op6，flags2 = fmt）
//===----------------------------------------------------------------------===//
bool decodeR3Fp(uint32_t w, Insn& d) {
  const uint32_t funct = (w >> 6) & 0xff;
  d.sub = static_cast<uint8_t>(funct >> 6);
  d.op = static_cast<uint8_t>(funct & 0x3f);
  d.fmt = static_cast<uint8_t>((w >> 4) & 0x3);
  const char* fn = fp_name(d.fmt);

  switch (d.sub) {
    case 0:  // 算术
      d.ops[0] = reg(d.rd);
      d.ops[1] = reg(d.rs1);
      if (d.op < 4) {
        static char gName[4][16];
        std::snprintf(gName[0], sizeof(gName[0]), "%s.%s", kFpArith[d.op], fn);
        d.group = ExecGroup::FpArith;
        d.mn = gName[0];
        d.nops = 3;
        d.ops[2] = reg(d.rs2);
        return true;
      }
      if (d.op == 5 || d.op == 6) {
        static char gMinMax[16];
        std::snprintf(gMinMax, sizeof(gMinMax), "%s.%s", kFpMinMax[d.op - 5], fn);
        d.group = ExecGroup::FpArith;
        d.mn = gMinMax;
        d.nops = 3;
        d.ops[2] = reg(d.rs2);
        return true;
      }
      if (d.op >= 0x10 && d.op <= 0x12) {
        static char gSgnj[16];
        std::snprintf(gSgnj, sizeof(gSgnj), "%s.%s", kFpSgnj[d.op - 0x10], fn);
        d.group = ExecGroup::FpArith;
        d.mn = gSgnj;
        d.nops = 3;
        d.ops[2] = reg(d.rs2);
        return true;
      }
      if (d.op == 0x13) {
        static char gSqrt[16];
        std::snprintf(gSqrt, sizeof(gSqrt), "fsqrt.%s", fn);
        d.group = ExecGroup::FpArith;
        d.mn = gSqrt;
        d.nops = 2;
        return true;
      }
      return false;

    case 1:  // FMA（两地址累加）
      if (d.op > 3) return false;
      {
        static char gFma[16];
        std::snprintf(gFma, sizeof(gFma), "%s.%s", kFpFma[d.op], fn);
        d.group = ExecGroup::FpFma;
        d.mn = gFma;
      }
      d.nops = 3;
      d.ops[0] = reg(d.rd);
      d.ops[1] = reg(d.rs1);
      d.ops[2] = reg(d.rs2);
      return true;

    case 2:  // 比较（0-2）+ FP->整数（op 8-23）
      if (d.op < 3) {
        static char gCmp[16];
        std::snprintf(gCmp, sizeof(gCmp), "%s.%s", kFpCmp[d.op], fn);
        d.group = ExecGroup::FpCmp;
        d.mn = gCmp;
        d.nops = 3;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        d.ops[2] = reg(d.rs2);
        return true;
      }
      if (d.op >= 8 && d.op < 24) {
        const int q = d.op - 8, f = q / 4, kind = q % 4;
        static char gF2i[24];
        std::snprintf(gF2i, sizeof(gF2i), "fcvt.%s.%s", kIntKind[kind], fp_name(f));
        d.group = ExecGroup::FpCmp;  // 与比较同组：结果写通用寄存器
        d.mn = gF2i;
        d.nops = 2;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        return true;
      }
      return false;

    case 3:  // 转换/分类
      if (d.op < 42) {  // fp <-> fp：op = 6*src + dst'
        const int src = d.op / 6, dd = d.op % 6;
        const int dst = (dd < src) ? dd : dd + 1;
        static char gCvt[24];
        std::snprintf(gCvt, sizeof(gCvt), "fcvt.%s.%s", fp_name(dst), fp_name(src));
        d.group = ExecGroup::FpCvt;
        d.mn = gCvt;
        d.nops = 2;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        return true;
      }
      if (d.op < 46) {  // fclass：op = 42 + fmt
        static char gClass[16];
        std::snprintf(gClass, sizeof(gClass), "fclass.%s", fp_name(d.op - 42));
        d.group = ExecGroup::FpCvt;
        d.mn = gClass;
        d.nops = 2;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        return true;
      }
      if (d.op >= 48) {  // 整数 -> FP：op = 48 + fmt*4 + kind
        const int q = d.op - 48, f = q / 4, kind = q % 4;
        static char gI2f[24];
        std::snprintf(gI2f, sizeof(gI2f), "fcvt.%s.%s", fp_name(f), kIntKind[kind]);
        d.group = ExecGroup::FpCvt;
        d.mn = gI2f;
        d.nops = 2;
        d.ops[0] = reg(d.rd);
        d.ops[1] = reg(d.rs1);
        return true;
      }
      return false;

    default:
      return false;
  }
}

//===----------------------------------------------------------------------===//
// class 2：ALU/CSEL（rd6, rs1 6, subop1, 15 位）
//===----------------------------------------------------------------------===//
bool decodeAluCsel(uint32_t w, Insn& d) {
  d.sub = static_cast<uint8_t>((w >> 19) & 1);
  if (d.sub == 0) {  // I-ALU：funct4[18:15] + imm11[14:4]
    d.op = static_cast<uint8_t>((w >> 15) & 0xf);
    d.imm = sext((w >> 4) & 0x7ff, 11);
    if (d.op >= 16 || !kIalu[d.op]) return false;
    d.group = ExecGroup::IAlu;
    d.mn = kIalu[d.op];
    d.nops = 3;
    d.ops[0] = reg(d.rd);
    d.ops[1] = reg(d.rs1);
    d.ops[2] = imm(d.imm);
    return true;
  }

  d.op = static_cast<uint8_t>((w >> 17) & 0x3);  // funct2[18:17]
  if (d.op == 0) {  // csel：rs2 6[16:11] + cr4[10:7]
    d.rs2 = static_cast<uint8_t>((w >> 11) & 0x3f);
    d.cond = static_cast<uint8_t>((w >> 7) & 0xf);
    d.group = ExecGroup::Csel;
    d.mn = "csel";
    d.nops = 4;
    d.ops[0] = reg(d.rd);
    d.ops[1] = reg(d.rs1);
    d.ops[2] = reg(d.rs2);
    d.ops[3] = cond(d.cond);
    return true;
  }
  if (d.op == 1) {  // cmov：cr4[10:7]
    d.cond = static_cast<uint8_t>((w >> 7) & 0xf);
    d.group = ExecGroup::Csel;
    d.mn = "cmov";
    d.nops = 3;
    d.ops[0] = reg(d.rd);
    d.ops[1] = reg(d.rs1);
    d.ops[2] = cond(d.cond);
    return true;
  }
  if (d.op == 2) {  // cseli：imm7[16:10] + cr4[9:6]
    d.imm = sext((w >> 10) & 0x7f, 7);
    d.cond = static_cast<uint8_t>((w >> 6) & 0xf);
    d.group = ExecGroup::Csel;
    d.mn = "cseli";
    d.nops = 4;
    d.ops[0] = reg(d.rd);
    d.ops[1] = reg(d.rs1);
    d.ops[2] = imm(d.imm);
    d.ops[3] = cond(d.cond);
    return true;
  }
  return false;  // funct 3 预留
}

//===----------------------------------------------------------------------===//
// class 3：LOAD/STORE（rd6, rs1 6, funct4[19:16], imm12[15:4]，按访问宽度缩放）
//===----------------------------------------------------------------------===//
bool decodeLoadStore(uint32_t w, Insn& d) {
  d.op = static_cast<uint8_t>((w >> 16) & 0xf);
  const int64_t raw = sext((w >> 4) & 0xfff, 12);
  int64_t scale;
  if (d.op < 8)
    scale = (d.op == 0 || d.op == 1) ? 1 : (d.op == 2 || d.op == 3) ? 2
          : (d.op == 4 || d.op == 5) ? 4 : 8;
  else if (d.op < 13)
    scale = (d.op == 8) ? 1 : (d.op == 9) ? 2 : (d.op == 10) ? 4 : 8;
  else
    return false;  // funct 13-15 预留

  d.imm = raw * scale;
  d.group = ExecGroup::LoadStore;
  d.mn = (d.op < 8) ? kLoadNames[d.op] : kStoreNames[d.op - 8];
  // 汇编顺序：数据寄存器 rd, 偏移, 基址 rs1
  d.nops = 3;
  d.ops[0] = reg(d.rd);
  d.ops[1] = imm(d.imm);
  d.ops[2] = reg(d.rs1);
  return true;
}

//===----------------------------------------------------------------------===//
// class 4：SYSTEM（rd6, subop1, 21 位）
//===----------------------------------------------------------------------===//
bool decodeSystem(uint32_t w, Insn& d) {
  d.sub = static_cast<uint8_t>((w >> 25) & 1);
  if (d.sub == 0) {  // CSR：rs1 6[24:19] + funct3[18:16] + csr12[15:4]
    const uint32_t rv = (w >> 19) & 0x3f;
    d.op = static_cast<uint8_t>((w >> 16) & 0x7);
    d.imm = static_cast<int64_t>((w >> 4) & 0xfff);
    if (d.op > 5) return false;
    d.rs1 = static_cast<uint8_t>(rv);
    d.group = ExecGroup::Csr;
    d.mn = kCsrNames[d.op];
    d.nops = 3;
    d.ops[0] = reg(d.rd);
    d.ops[1] = imm(d.imm);
    d.ops[2] = (d.op & 1) ? imm(static_cast<int64_t>(rv & 0x1f)) : reg(rv);
    return true;
  }

  d.op = static_cast<uint8_t>((w >> 22) & 0x7);  // funct3[24:22] + imm18[21:4]
  d.imm = static_cast<int64_t>((w >> 4) & 0x3ffff);
  d.group = ExecGroup::SysTUpper;
  if (d.op == 0 || d.op == 1) {  // lu12i / auipc
    d.imm = sext(static_cast<uint64_t>(d.imm), 18);
    d.mn = kSysUpperNames[d.op];
    d.nops = 2;
    d.ops[0] = reg(d.rd);
    d.ops[1] = imm(d.imm);
    return true;
  }
  if (d.op == 2) {  // SYS：imm18 = 系统操作号
    const uint32_t sys = static_cast<uint32_t>(d.imm);
    if (sys > 7) return false;
    d.mn = kSysNames[sys];
    d.nops = (sys >= 6) ? 1 : 0;
    if (sys >= 6) d.ops[0] = reg(d.rd);
    return true;
  }
  return false;  // funct3 3-7 预留
}

//===----------------------------------------------------------------------===//
// class 5：BRANCH（bits[31:26]=第一操作数, bits[25:20]=第二寄存器/位号,
//                  funct4[19:16], off12[15:4]×4）
//===----------------------------------------------------------------------===//
bool decodeBranch(uint32_t w, Insn& d) {
  d.op = static_cast<uint8_t>((w >> 16) & 0xf);
  d.imm = sext((w >> 4) & 0xfff, 12) * 4;
  d.rs2 = static_cast<uint8_t>((w >> 20) & 0x3f);  // bits[25:20]
  d.group = ExecGroup::Branch;
  if (d.op < 6) {
    d.mn = kBrCond[d.op];
    d.nops = 3;
    d.ops[0] = reg(d.rd);
    d.ops[1] = reg(d.rs2);
    d.ops[2] = imm(d.imm);
    return true;
  }
  if (d.op < 12) {
    d.mn = kBrZero[d.op - 6];
    d.nops = 2;
    d.ops[0] = reg(d.rd);
    d.ops[1] = imm(d.imm);
    return true;
  }
  if (d.op < 14) {
    d.mn = (d.op == 12) ? "tbz" : "tbnz";
    d.nops = 3;
    d.ops[0] = reg(d.rd);
    d.ops[1] = imm(static_cast<int64_t>(d.rs2 & 0x3f));
    d.ops[2] = imm(d.imm);
    return true;
  }
  return false;  // funct 14-15 预留
}

//===----------------------------------------------------------------------===//
// class 6：JAL/JALR（rd6, subop1, 21 位）
//===----------------------------------------------------------------------===//
bool decodeJalJalr(uint32_t w, Insn& d) {
  d.sub = static_cast<uint8_t>((w >> 25) & 1);
  if (d.sub == 0) {  // JAL：off21[24:4]×4
    d.imm = sext((w >> 4) & 0x1fffff, 21) * 4;
    d.group = ExecGroup::Jal;
    d.mn = "jal";
    d.nops = 2;
    d.ops[0] = reg(d.rd);
    d.ops[1] = imm(d.imm);
    return true;
  }
  d.rs1 = static_cast<uint8_t>((w >> 19) & 0x3f);  // JALR：rs1 6[24:19] + imm15[18:4]
  d.imm = sext((w >> 4) & 0x7fff, 15);
  d.group = ExecGroup::Jalr;
  d.mn = "jalr";
  d.nops = 3;
  d.ops[0] = reg(d.rd);
  d.ops[1] = reg(d.rs1);
  d.ops[2] = imm(d.imm);
  return true;
}

}  // namespace

bool decode(uint32_t word, Insn& out) {
  out = Insn();
  out.word = word;
  out.cls = static_cast<InsnClass>((word >> 1) & 7);
  out.rd = static_cast<uint8_t>((word >> 26) & 0x3f);
  out.rs1 = static_cast<uint8_t>((word >> 20) & 0x3f);
  out.rs2 = static_cast<uint8_t>((word >> 14) & 0x3f);
  if (word & 1) return false;  // bit0=1：64 位扩展，预留

  switch (out.cls) {
    case InsnClass::R3Int: return decodeR3Int(word, out);
    case InsnClass::R3Fp: return decodeR3Fp(word, out);
    case InsnClass::AluCsel: return decodeAluCsel(word, out);
    case InsnClass::LoadStore: return decodeLoadStore(word, out);
    case InsnClass::System: return decodeSystem(word, out);
    case InsnClass::Branch: return decodeBranch(word, out);
    case InsnClass::JalJalr: return decodeJalJalr(word, out);
    case InsnClass::Reserved:
    default:
      return false;  // class 7 预留
  }
}

std::string format_insn(const Insn& insn) {
  char buf[160];
  int off = std::snprintf(buf, sizeof(buf), "%s", insn.mn);
  for (int i = 0; i < insn.nops && off < static_cast<int>(sizeof(buf)); ++i) {
    const char* sep = (i == 0) ? " " : ", ";
    const int64_t v = insn.ops[i].value;
    if (insn.ops[i].kind == kReg)
      off += std::snprintf(buf + off, sizeof(buf) - off, "%sr%lld", sep, (long long)v);
    else if (insn.ops[i].kind == kCond)
      off += std::snprintf(buf + off, sizeof(buf) - off, "%sc%lld", sep, (long long)v);
    else
      off += std::snprintf(buf + off, sizeof(buf) - off, "%s%lld", sep, (long long)v);
  }
  return std::string(buf);
}

}  // namespace rm

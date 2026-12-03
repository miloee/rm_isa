//===- rm_insn.h - RM ISA v1.3.1 instruction representation ----*- C++ -*-===//
//
// RM 编码规范 v1.3.1:
//   bit0 = 长度：0 = 32 位标量，1 = 64 位扩展（预留）
//   class = bits[3:1]（8 类），payload = bits[31:4]
//   寄存器 6 位：统一寄存器文件 r0..r63（ADR-001，FP 与标量共用，
//   r0-r15 为条件寄存器 c0-c15，r0 不是硬连零）
//
// 该文件只定义“译码后的指令”结构，不含任何执行逻辑；执行分派见
// rm_processor.cc（按 ExecGroup 调用 rm_exec_*.cc）。
//
//===----------------------------------------------------------------------===//
#ifndef RM_RM_INSN_H
#define RM_RM_INSN_H

#include <cstdint>

namespace rm {

// class = bits[3:1]
enum class InsnClass : uint8_t {
  R3Int = 0,    // R3 整数
  R3Fp = 1,     // R3 FP
  AluCsel = 2,  // ALU/CSEL
  LoadStore = 3,// LOAD/STORE
  System = 4,   // SYSTEM
  Branch = 5,   // BRANCH
  JalJalr = 6,  // JAL/JALR
  Reserved = 7, // class 7 预留
};

// FP 格式编号（规范附录 A.3：0=s 1=d 2=h 3=bf 4=e4m3 5=e5m2 6=ue5m3）
// 注意：编码里的 flags2 只有 2 位，直接表达 0..3；fp8 (4/5/6) 只出现在
// fp<->fp 转换的 src/dst 字段中。
enum class FpFmt : uint8_t {
  S = 0,
  D = 1,
  H = 2,
  BF = 3,
  E4M3 = 4,
  E5M2 = 5,
  UE5M3 = 6,
};

// 执行分派组：译码时把 class+group/subop 折叠成 ExecGroup，
// 处理器 step() 只对这一枚举做一次 switch。
enum class ExecGroup : uint8_t {
  None = 0,
  IntAlu,      // class 0 group 0：整数 ALU（含 W 扩展 / mulh 家族）
  IntBit,      // class 0 group 1：位操作
  IntUnary,    // class 0 group 2：一元/伪操作
  IntIndexMem, // class 0 group 3：索引访存 lbx..sdx
  Atomic,      // class 0 group 4：AMO / CAS
  FpArith,     // class 1 group 0：FP 算术
  FpFma,       // class 1 group 1：FMA（两地址累加形式）
  FpCmp,       // class 1 group 2：比较 + FP->int 转换
  FpCvt,       // class 1 group 3：fp<->fp 转换 / fclass / int->FP
  IAlu,        // class 2 subop 0：立即数 ALU
  Csel,        // class 2 subop 1：csel / cmov / cseli
  LoadStore,   // class 3：load/store（imm12 缩放）
  Csr,         // class 4 subop 0：CSR
  SysTUpper,   // class 4 subop 1：lu12i / auipc / SYS
  Branch,      // class 5
  Jal,         // class 6 subop 0
  Jalr,        // class 6 subop 1
};

// 反汇编形式操作数类型（trace / 差分测试用）
enum OperandKind : uint8_t { kReg = 0, kImm = 1, kCond = 2 };

struct Operand {
  OperandKind kind = kReg;
  int64_t value = 0;
};

struct Insn {
  uint32_t word = 0;          // 原始编码
  uint64_t pc = 0;            // 本指令地址（执行器设置）
  InsnClass cls = InsnClass::Reserved;
  ExecGroup group = ExecGroup::None;
  uint8_t sub = 0;            // class 0/1: group(3/2 位)；class 2/4/6: subop
  uint8_t op = 0;             // sub 内的 functor
  uint8_t fmt = 0;            // class 1：flags2 = fmt
  uint8_t rd = 0;             // bits[31:26]
  uint8_t rs1 = 0;            // bits[25:20]
  uint8_t rs2 = 0;            // bits[19:14]
  uint8_t cond = 0;           // CSEL 条件寄存器号 c0-c15
  int64_t imm = 0;            // 已按访问宽度/指令单位缩放的立即数
  uint8_t nops = 0;           // 汇编形式操作数个数
  Operand ops[4];             // 汇编形式操作数
  const char* mn = "";        // 助记符（静态字符串）
};

}  // namespace rm

#endif  // RM_RM_INSN_H

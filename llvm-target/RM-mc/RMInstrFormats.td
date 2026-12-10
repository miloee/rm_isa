//===- RMInstrFormats.td - RM Instruction Formats --------*- tablegen -*-===//
//
// RM encoding specification v1.3.1 (docs/RM-编码规范-v1.md).
//
// 32-bit fixed length, no compressed forms:
//   Inst{0}    = 0        (length; 1 is reserved for a future 64-bit space)
//   Inst{3-1}  = class    0 R3-int, 1 R3-fp, 2 ALU/CSEL, 3 LOAD/STORE,
//                         4 SYSTEM, 5 BRANCH, 6 JAL/JALR, 7 reserved
//   Inst{31-4} = payload  (28 bits, layout selected by class)
//
// Class layouts (all fields little-end first, MSB..LSB ranges as Inst{hi-lo}):
//   R3  int/fp : rd[31:26] rs1[25:20] rs2[19:14] funct8[13:6] flags2[5:4]
//   I-ALU      : rd[31:26] rs1[25:20] subop[19]=0 funct4[18:15] imm11[14:4]
//   CSEL/CMOV  : rd[31:26] rs1[25:20] subop[19]=1 funct2[18:17]
//                csel: rs2[16:11] cr[10:7] ; cmov: rs1[16:11] cr[10:7]
//   CSELI      : rd[31:26] rs1[25:20] subop[19]=1 funct2[18:17]=2
//                imm7[16:10] cr[9:6]
//   LOAD/STORE : rd[31:26] rs1[25:20] funct4[19:16] imm12[15:4] (scaled)
//   CSR        : rd[31:26] subop[25]=0 rs1[24:19] funct3[18:16] csr12[15:4]
//   SYS/U      : rd[31:26] subop[25]=1 funct3[24:22] imm18[21:4]
//   BRANCH     : rs1[31:26] rs2[25:20] funct4[19:16] off12[15:4] (off/4)
//   JAL        : rd[31:26] subop[25]=0 off21[24:4] (off/4)
//   JALR       : rd[31:26] subop[25]=1 rs1[24:19] imm15[18:4]
//
//===----------------------------------------------------------------------===//

class InstRM<bits<3> cls, dag outs, dag ins, string asmstr> : Instruction {
  field bits<32> Inst;
  let Size = 4;
  let Namespace = "RM";
  let DecoderNamespace = "RM";
  let Inst{3-1} = cls;
  let Inst{0} = 0;
  dag OutOperandList = outs;
  dag InOperandList = ins;
  let AsmString = asmstr;
  let Pattern = [];
}

//===----------------------------------------------------------------------===//
// class 0/1 -- R3: three register operands (rd, rs1, rs2)
//   funct8 = group3 << 5 | op5        (integer)
//   funct8 = group2 << 6 | op6        (FP)
//   flags2 = 0 (integer) / fp format id (FP: s=0 d=1 h=2 bf=3)
//===----------------------------------------------------------------------===//

class RM_R3<bits<3> cls, bits<8> funct8, bits<2> flags, dag outs, dag ins,
            string asmstr>
    : InstRM<cls, outs, ins, asmstr> {
  // 纯运算（含 FP）：无副作用，可以被 MachineLICM 提升、被调度器重排。
  // 注意 AMO/CAS 也派生自本类，但它们在 RMInstrInfo.td 里显式
  // mayLoad/mayStore（以及 hasSideEffects=1），安全性由那些标记保证。
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1; bits<6> rs2;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = rs2;
  let Inst{13-6} = funct8;
  let Inst{5-4} = flags;
}

// AMO / CAS：读写内存的原子操作，必须保留副作用，不能继承 RM_R3 的
// hasSideEffects = 0。
class RM_R3Mem<bits<3> cls, bits<8> funct8, bits<2> flags, dag outs, dag ins,
               string asmstr>
    : RM_R3<cls, funct8, flags, outs, ins, asmstr> {
  let mayLoad = 1;
  let mayStore = 1;
  let hasSideEffects = 1;
}

// 索引访存：编码与 RM_R3 相同，但确实访问内存。必须在 TableGen 里声明
// mayLoad/mayStore——否则 hasSideEffects=0 + 没有任何内存标记会让 LLVM 把它们
// 当成纯 ALU：MachineLICM 可把 load 提出循环、machine CSE 可合并两次 load、
// 调度器可把它们越过 store 重排。AMO/CAS 另有 RM_R3Mem（读写 + 有副作用）。
class RM_R3Load<bits<3> cls, bits<8> funct8, bits<2> flags, dag outs, dag ins,
                string asmstr>
    : RM_R3<cls, funct8, flags, outs, ins, asmstr> {
  let mayLoad = 1;
}
class RM_R3Store<bits<3> cls, bits<8> funct8, bits<2> flags, dag outs, dag ins,
                 string asmstr>
    : RM_R3<cls, funct8, flags, outs, ins, asmstr> {
  let mayStore = 1;
}

// Two-operand form (rs2 field forced to 0): unary, fp compare, fcvt, ...
class RM_R2<bits<3> cls, bits<8> funct8, bits<2> flags, dag outs, dag ins,
            string asmstr>
    : InstRM<cls, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = 0;
  let Inst{13-6} = funct8;
  let Inst{5-4} = flags;
}

// Register + 6-bit immediate (bseti/bclri/binvi/bexti): immediate in rs2 field
class RM_R2I<bits<3> cls, bits<8> funct8, bits<2> flags, dag outs, dag ins,
             string asmstr>
    : InstRM<cls, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1; bits<6> imm;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = imm;
  let Inst{13-6} = funct8;
  let Inst{5-4} = flags;
}

//===----------------------------------------------------------------------===//
// class 2 -- ALU/CSEL (subop bit19)
//===----------------------------------------------------------------------===//

class RM_I<bits<4> funct4, dag outs, dag ins, string asmstr>
    : InstRM<2, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1; bits<11> imm;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19} = 0;
  let Inst{18-15} = funct4;
  let Inst{14-4} = imm;
}

class RM_CSEL<dag outs, dag ins, string asmstr>
    : InstRM<2, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1; bits<6> rs2; bits<4> cr;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19} = 1;
  let Inst{18-17} = 0;
  let Inst{16-11} = rs2;
  let Inst{10-7} = cr;
  let Inst{6-4} = 0;
}

class RM_CMOV<dag outs, dag ins, string asmstr>
    : InstRM<2, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1; bits<4> cr;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19} = 1;
  let Inst{18-17} = 1;
  let Inst{16-11} = 0;
  let Inst{10-7} = cr;
  let Inst{6-4} = 0;
}

class RM_CSELI<dag outs, dag ins, string asmstr>
    : InstRM<2, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<6> rs1; bits<7> imm; bits<4> cr;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19} = 1;
  let Inst{18-17} = 2;
  let Inst{16-10} = imm;
  let Inst{9-6} = cr;
  let Inst{5-4} = 0;
}

//===----------------------------------------------------------------------===//
// class 3 -- LOAD/STORE: funct4[19:16] + imm12[15:4], immediate scaled by the
// access size of the funct (lb x1, lh x2, lw x4, ld/ldp x8; stores likewise).
//===----------------------------------------------------------------------===//

class RM_LOAD<bits<4> funct4, dag outs, dag ins, string asmstr>
    : InstRM<3, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<12> imm;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-16} = funct4;
  let Inst{15-4} = imm;
  let mayLoad = 1;
  let hasSideEffects = 0;
}

// Volatile loads/stores use the same encoding as ordinary loads/stores but
// carry hasSideEffects=1 so the optimizer never moves, merges or removes them.
// These are codegen-only instruction forms: RMMCInstLower maps them back to
// the ordinary opcode before MC emission, so assembly/MC output is identical.
class RM_LOAD_V<bits<4> funct4, dag outs, dag ins, string asmstr>
    : RM_LOAD<funct4, outs, ins, asmstr> {
  let hasSideEffects = 1;
  let isCodeGenOnly = 1;
}

class RM_STORE<bits<4> funct4, dag ins, string asmstr>
    : InstRM<3, (outs), ins, asmstr> {
  // The rd field holds the value being stored: it is an input, not a def.
  bits<6> rd; bits<6> rs1; bits<12> imm;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-16} = funct4;
  let Inst{15-4} = imm;
  let mayStore = 1;
  let hasSideEffects = 0;
}

class RM_STORE_V<bits<4> funct4, dag ins, string asmstr>
    : RM_STORE<funct4, ins, asmstr> {
  let hasSideEffects = 1;
  let isCodeGenOnly = 1;
}

//===----------------------------------------------------------------------===//
// class 4 -- SYSTEM: CSR (subop=0) and SYS/U (subop=1)
//===----------------------------------------------------------------------===//

class RM_CSR<bits<3> funct3, dag outs, dag ins, string asmstr>
    : InstRM<4, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<12> csr;
  let Inst{31-26} = rd;
  let Inst{25} = 0;
  let Inst{24-19} = rs1;
  let Inst{18-16} = funct3;
  let Inst{15-4} = csr;
}

class RM_SYS<bits<3> funct3, bits<18> imm18, string asmstr>
    : InstRM<4, (outs), (ins), asmstr> {
  let Inst{31-26} = 0;
  let Inst{25} = 1;
  let Inst{24-22} = funct3;
  let Inst{21-4} = imm18;
}

class RM_U<bits<3> funct3, dag outs, dag ins, string asmstr>
    : InstRM<4, outs, ins, asmstr> {
  let hasSideEffects = 0;
  bits<6> rd; bits<18> imm18;
  let Inst{31-26} = rd;
  let Inst{25} = 1;
  let Inst{24-22} = funct3;
  let Inst{21-4} = imm18;
}

//===----------------------------------------------------------------------===//
// class 5 -- BRANCH: rs1[31:26] rs2[25:20] funct4[19:16] off12[15:4] (off/4)
//===----------------------------------------------------------------------===//

class RM_B2<bits<4> funct4, dag outs, dag ins, string asmstr>
    : InstRM<5, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  // 条件分支允许 fall-through，不是 barrier（isBarrier 表示后面不会再有可执行代码）。
  let isBarrier = 0;
  bits<6> rs1; bits<6> rs2; bits<12> off12;
  let Inst{31-26} = rs1;
  let Inst{25-20} = rs2;
  let Inst{19-16} = funct4;
  let Inst{15-4} = off12;
}

class RM_B1<bits<4> funct4, dag outs, dag ins, string asmstr>
    : InstRM<5, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  // 条件分支允许 fall-through，不是 barrier（isBarrier 表示后面不会再有可执行代码）。
  let isBarrier = 0;
  bits<6> rs1; bits<12> off12;
  let Inst{31-26} = rs1;
  let Inst{25-20} = 0;
  let Inst{19-16} = funct4;
  let Inst{15-4} = off12;
}

class RM_BT<bits<4> funct4, dag outs, dag ins, string asmstr>
    : InstRM<5, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  // 条件分支允许 fall-through，不是 barrier（isBarrier 表示后面不会再有可执行代码）。
  let isBarrier = 0;
  bits<6> rs1; bits<6> bitpos; bits<12> off12;
  let Inst{31-26} = rs1;
  let Inst{25-20} = bitpos;
  let Inst{19-16} = funct4;
  let Inst{15-4} = off12;
}

//===----------------------------------------------------------------------===//
// class 6 -- JAL (subop=0) / JALR (subop=1)
//===----------------------------------------------------------------------===//

class RM_JAL<dag outs, dag ins, string asmstr>
    : InstRM<6, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  bits<6> rd; bits<21> off21;
  let Inst{31-26} = rd;
  let Inst{25} = 0;
  let Inst{24-4} = off21;
}

class RM_JALR<dag outs, dag ins, string asmstr>
    : InstRM<6, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  bits<6> rd; bits<6> rs1; bits<15> imm;
  let Inst{31-26} = rd;
  let Inst{25} = 1;
  let Inst{24-19} = rs1;
  let Inst{18-4} = imm;
}

//===----------------------------------------------------------------------===//
// Assembler-only pseudo instructions (expanded in RMAsmParser before emission)
//===----------------------------------------------------------------------===//

class RM_AsmPseudo<dag outs, dag ins, string asmstr> : Instruction {
  let Namespace = "RM";
  let isPseudo = 1;
  let Size = 0;
  dag OutOperandList = outs;
  dag InOperandList = ins;
  let AsmString = asmstr;
  let Pattern = [];
}

//===----------------------------------------------------------------------===//
// CodeGen pseudo instructions
//===----------------------------------------------------------------------===//

class RM_Pseudo<dag outs, dag ins, list<dag> pattern>
    : Instruction {
  let Namespace = "RM";
  let isPseudo = 1;
  let isCodeGenOnly = 1;
  let Size = 4;
  dag OutOperandList = outs;
  dag InOperandList = ins;
  let Pattern = pattern;
}

let Defs = [R18], Uses = [R18] in {
def ADJCALLSTACKDOWN : RM_Pseudo<(outs), (ins i64imm:$amt1, i64imm:$amt2),
                                 [(callseq_start timm:$amt1, timm:$amt2)]>;
def ADJCALLSTACKUP   : RM_Pseudo<(outs), (ins i64imm:$amt1, i64imm:$amt2),
                                 [(callseq_end timm:$amt1, timm:$amt2)]>;
}

// Branch/call pseudos: JAL with a fixed rd.  JAL's rd is an explicit def, so
// the "no link register" / "link to ra" forms are separate codegen pseudos and
// are expanded to JAL in RMMCInstLower.
def off21cg : Operand<iPTR>;

// 条件选择（codegen-only）：rd = cond(bit0) ? rs1 : rs2。
// AsmPrinter 展开为 "mv r15, cond; csel rd, rs1, rs2, r15"；
// r15(c15) 在 getReservedRegs 里保留，专用于把条件值搬进 c0-c15 区。
def CSEL_CG : RM_Pseudo<(outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2, GPR:$cond), []>;

// 融合乘加（codegen-only）：rd = c + rs1*rs2。
// ISA 的 fmadd.* 是两地址累加形式（rd = rd + rs1*rs2），所以伪指令把 rd 和加数
// $c 约束成同一个寄存器：TwoAddressInstructionPass 会插一条 copy c -> rd（通常能
// 被寄存器合并掉），AsmPrinter 只发一条 fmadd.*。于是 fmul+fadd 两条变一条。
let Constraints = "$rd = $c" in {
def FMADD_CG_D  : RM_Pseudo<(outs GPR:$rd), (ins GPR:$c, GPR:$rs1, GPR:$rs2), []>;
def FMADD_CG_S  : RM_Pseudo<(outs GPR:$rd), (ins GPR:$c, GPR:$rs1, GPR:$rs2), []>;
def FMADD_CG_H  : RM_Pseudo<(outs GPR:$rd), (ins GPR:$c, GPR:$rs1, GPR:$rs2), []>;
def FMADD_CG_BF : RM_Pseudo<(outs GPR:$rd), (ins GPR:$c, GPR:$rs1, GPR:$rs2), []>;
}

def B : RM_Pseudo<(outs), (ins off21cg:$off21), []> {
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}
let isCall = 1,
    // 调用破坏除 sp(r18) 与 CSR_RM 里那 8 个 callee-saved 寄存器之外的
    // 所有寄存器。这里必须与 RMCallingConv.td 的 CSR_RM 精确互补：
    // 如果某个 callee-saved 寄存器仍出现在下面这个显式 Defs 列表里，它的
    // 隐式定义会"杀死"跨调用活值的活跃区间（寄存器分配器会把它当成死值，
    // 或者每次调用后重新加载），callee-saved 就完全失效了。
    // 注意 ra(r16) 也是调用破坏的：调用用 jal r16 写入链接地址，所以 r16
    // 不能在调用间保存值；callee 的返回地址由序言保存到栈槽、尾声恢复。
    // r63（编译器零寄存器）不在这里，也不在 CSR_RM 里：它是"进程入口为 0、
    // 之后只读"的不变量（见 RMFrameLowering 的说明），调用既不写也不破坏它。
    Defs = [R0, R1, R2, R3, R4, R5, R6, R7, R15, R16, R17, R20, R21, R22, R23, R24, R25, R26, R27, R28, R37, R38, R39, R40, R41, R42, R43, R44, R45, R46, R47, R48, R49, R50, R51, R52, R53, R54, R55, R56, R57, R58, R59, R60, R61, R62] in {
// 直接调用：jal r16, target（target 为符号）
def BL : RM_Pseudo<(outs), (ins off21cg:$off21), []> {
  // 调用不是终止指令：它返回后继续执行。
}

// 间接调用：jalr r16, rs, 0（函数指针/寄存器目标）
def CALLR : RM_Pseudo<(outs), (ins GPR:$rs1), []>;
}
// brind rs：间接跳转（jalr r0, rs, 0），用于跳转表/switch（BR_JT 展开后的 BRIND）。
let isBranch = 1, isTerminator = 1, isBarrier = 1 in
def BRIND : RM_Pseudo<(outs), (ins GPR:$rs1), []>;

// ret = jalr r0, ra, 0 (expanded in RMMCInstLower)
def RET : RM_Pseudo<(outs), (ins), []> {
  // 返回指令不读任何操作数，但返回寄存器 r21 必须在 RET 处仍被使用，
  // 否则 RA/死代码消除会把 "$r21 = COPY 返回值" 当成死拷贝删掉（-O2 暴露）。
  let Uses = [R21];
  let isReturn = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}

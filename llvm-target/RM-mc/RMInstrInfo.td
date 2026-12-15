//===- RMInstrInfo.td - RM Instruction Definitions --------*- tablegen -*-===//
//
// 自动生成，请勿手改：RM-mc/utils/gen-rm-instrs.mjs（输入 RM-Test-Vectors-v13-full.csv）。
// 每个 def 对应编码规范 v1.3.1 表内的一条指令；生成器已逐条重算编码并与 CSV 断言一致。
//

include "RMInstrFormats.td"

// 汇编器操作数匹配类：zimm6 同时接受寄存器（统一寄存器文件）和 6 位立即数。
def ZImm6AsmOperand : AsmOperandClass {
  let Name = "ZImm6";
  let PredicateMethod = "isZImm6";
  let RenderMethod = "addZImm6Operands";
}

// 操作数类型（汇编匹配 / 编码 / 反汇编共用的元信息）
def simm11 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = "DecodeSImm<11>"; }
def simm15 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = "DecodeSImm<15>"; }
def uimm6  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = "DecodeUImm<6>"; }
def uimm7  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = "DecodeUImm<7>"; }
def uimm18 : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let EncoderMethod = "getUImm18"; let DecoderMethod = "DecodeUImm<18>"; }
def imm32  : Operand<i64> { let ParserMatchClass = ImmAsmOperand; }
def csr12  : Operand<i32> { let ParserMatchClass = ImmAsmOperand; let DecoderMethod = "DecodeUImm<12>"; }
def zimm6  : Operand<i32> { let ParserMatchClass = ZImm6AsmOperand; let DecoderMethod = "DecodeUImm<6>"; }

// 分支/跳转目标：编码时除以 4（或直接产生 PC-relative fixup）
def off12 : Operand<iPTR> {
  let ParserMatchClass = ImmAsmOperand;
  let EncoderMethod = "getBranchTarget";
  let DecoderMethod = "DecodeSImmScaled<12,2>";
}
def off21 : Operand<iPTR> {
  let ParserMatchClass = ImmAsmOperand;
  let EncoderMethod = "getJALTarget";
  let DecoderMethod = "DecodeSImmScaled<21,2>";
}

// 访存立即数：按访问大小缩放（lb x1 / lh x2 / lw x4 / ld,ldp,stp x8）
def memimm1 : Operand<iPTR> {
  let ParserMatchClass = ImmAsmOperand;
  let EncoderMethod = "getMemImm1";
  let DecoderMethod = "DecodeSImmScaled<12,0>";
}
def memimm2 : Operand<iPTR> {
  let ParserMatchClass = ImmAsmOperand;
  let EncoderMethod = "getMemImm2";
  let DecoderMethod = "DecodeSImmScaled<12,1>";
}
def memimm4 : Operand<iPTR> {
  let ParserMatchClass = ImmAsmOperand;
  let EncoderMethod = "getMemImm4";
  let DecoderMethod = "DecodeSImmScaled<12,2>";
}
def memimm8 : Operand<iPTR> {
  let ParserMatchClass = ImmAsmOperand;
  let EncoderMethod = "getMemImm8";
  let DecoderMethod = "DecodeSImmScaled<12,3>";
}

// li rd, imm: assembler pseudo, expanded to a lu12i + addi sequence by
// RMAsmParser (the encoding has no single-instruction load-immediate form).
def LI : RM_AsmPseudo<(outs GPR:$rd), (ins imm32:$imm), "li $rd, $imm">;

def ADD : RM_R3<0, 0x0, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "add $rd, $rs1, $rs2">;
def SUB : RM_R3<0, 0x1, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "sub $rd, $rs1, $rs2">;
def AND : RM_R3<0, 0xA, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "and $rd, $rs1, $rs2">;
def OR : RM_R3<0, 0xB, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "or $rd, $rs1, $rs2">;
def XOR : RM_R3<0, 0xC, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "xor $rd, $rs1, $rs2">;
def NOR : RM_R3<0, 0xD, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "nor $rd, $rs1, $rs2">;
def SLL : RM_R3<0, 0x7, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "sll $rd, $rs1, $rs2">;
def SRL : RM_R3<0, 0x8, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "srl $rd, $rs1, $rs2">;
def SRA : RM_R3<0, 0x9, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "sra $rd, $rs1, $rs2">;
def SLT : RM_R3<0, 0xE, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "slt $rd, $rs1, $rs2">;
def SLTU : RM_R3<0, 0xF, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "sltu $rd, $rs1, $rs2">;
def MUL : RM_R3<0, 0x2, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "mul $rd, $rs1, $rs2">;
def MULH : RM_R3<0, 0x1A, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "mulh $rd, $rs1, $rs2">;
def MULHU : RM_R3<0, 0x1C, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "mulhu $rd, $rs1, $rs2">;
def MULHSU : RM_R3<0, 0x1B, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "mulhsu $rd, $rs1, $rs2">;
def DIV : RM_R3<0, 0x3, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "div $rd, $rs1, $rs2">;
def DIVU : RM_R3<0, 0x47, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "divu $rd, $rs1, $rs2">;
def REM : RM_R3<0, 0x4, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "rem $rd, $rs1, $rs2">;
def REMU : RM_R3<0, 0x48, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "remu $rd, $rs1, $rs2">;
def ADDW : RM_R3<0, 0x10, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "addw $rd, $rs1, $rs2">;
def SUBW : RM_R3<0, 0x11, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "subw $rd, $rs1, $rs2">;
def SLLW : RM_R3<0, 0x12, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "sllw $rd, $rs1, $rs2">;
def SRLW : RM_R3<0, 0x13, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "srlw $rd, $rs1, $rs2">;
def SRAW : RM_R3<0, 0x14, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "sraw $rd, $rs1, $rs2">;
def MULW : RM_R3<0, 0x15, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "mulw $rd, $rs1, $rs2">;
def DIVW : RM_R3<0, 0x16, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "divw $rd, $rs1, $rs2">;
def DIVUW : RM_R3<0, 0x17, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "divuw $rd, $rs1, $rs2">;
def REMW : RM_R3<0, 0x18, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "remw $rd, $rs1, $rs2">;
def REMUW : RM_R3<0, 0x19, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "remuw $rd, $rs1, $rs2">;
def SLLI : RM_I<0x7, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "slli $rd, $rs1, $imm">;
def SRLI : RM_I<0x8, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "srli $rd, $rs1, $imm">;
def SRAI : RM_I<0x9, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "srai $rd, $rs1, $imm">;
def CLZ : RM_R2<0, 0x20, 0, (outs GPR:$rd), (ins GPR:$rs1), "clz $rd, $rs1">;
def CTZ : RM_R2<0, 0x21, 0, (outs GPR:$rd), (ins GPR:$rs1), "ctz $rd, $rs1">;
def CPOP : RM_R2<0, 0x22, 0, (outs GPR:$rd), (ins GPR:$rs1), "cpop $rd, $rs1">;
def REV8 : RM_R2<0, 0x23, 0, (outs GPR:$rd), (ins GPR:$rs1), "rev8 $rd, $rs1">;
def REV16 : RM_R2<0, 0x24, 0, (outs GPR:$rd), (ins GPR:$rs1), "rev16 $rd, $rs1">;
def ROL : RM_R3<0, 0x25, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "rol $rd, $rs1, $rs2">;
def ROR : RM_R3<0, 0x26, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "ror $rd, $rs1, $rs2">;
def ANDN : RM_R3<0, 0x27, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "andn $rd, $rs1, $rs2">;
def ORN : RM_R3<0, 0x28, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "orn $rd, $rs1, $rs2">;
def XNOR : RM_R3<0, 0x29, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "xnor $rd, $rs1, $rs2">;
def MIN : RM_R3<0, 0x5, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "min $rd, $rs1, $rs2">;
def MAX : RM_R3<0, 0x6, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "max $rd, $rs1, $rs2">;
def MINU : RM_R3<0, 0x1D, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "minu $rd, $rs1, $rs2">;
def MAXU : RM_R3<0, 0x1E, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "maxu $rd, $rs1, $rs2">;
def SEXT_B : RM_R2<0, 0x2A, 0, (outs GPR:$rd), (ins GPR:$rs1), "sext.b $rd, $rs1">;
def SEXT_H : RM_R2<0, 0x2B, 0, (outs GPR:$rd), (ins GPR:$rs1), "sext.h $rd, $rs1">;
def ZEXT_B : RM_R2<0, 0x2C, 0, (outs GPR:$rd), (ins GPR:$rs1), "zext.b $rd, $rs1">;
def ZEXT_H : RM_R2<0, 0x2D, 0, (outs GPR:$rd), (ins GPR:$rs1), "zext.h $rd, $rs1">;
def ORC_B : RM_R2<0, 0x2E, 0, (outs GPR:$rd), (ins GPR:$rs1), "orc.b $rd, $rs1">;
def PACK : RM_R3<0, 0x2F, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "pack $rd, $rs1, $rs2">;
def PACKH : RM_R3<0, 0x30, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "packh $rd, $rs1, $rs2">;
def BSET : RM_R3<0, 0x35, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "bset $rd, $rs1, $rs2">;
def BCLR : RM_R3<0, 0x31, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "bclr $rd, $rs1, $rs2">;
def BINV : RM_R3<0, 0x33, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "binv $rd, $rs1, $rs2">;
def BEXT : RM_R3<0, 0x37, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "bext $rd, $rs1, $rs2">;
def BSETI : RM_R2I<0, 0x36, 0, (outs GPR:$rd), (ins GPR:$rs1, uimm6:$imm), "bseti $rd, $rs1, $imm">;
def BCLRI : RM_R2I<0, 0x32, 0, (outs GPR:$rd), (ins GPR:$rs1, uimm6:$imm), "bclri $rd, $rs1, $imm">;
def BINVI : RM_R2I<0, 0x34, 0, (outs GPR:$rd), (ins GPR:$rs1, uimm6:$imm), "binvi $rd, $rs1, $imm">;
def BEXTI : RM_R2I<0, 0x38, 0, (outs GPR:$rd), (ins GPR:$rs1, uimm6:$imm), "bexti $rd, $rs1, $imm">;
def MV : RM_R2<0, 0x40, 0, (outs GPR:$rd), (ins GPR:$rs1), "mv $rd, $rs1">;
def NEG : RM_R2<0, 0x41, 0, (outs GPR:$rd), (ins GPR:$rs1), "neg $rd, $rs1">;
def NOT : RM_R2<0, 0x42, 0, (outs GPR:$rd), (ins GPR:$rs1), "not $rd, $rs1">;
def SLTZ : RM_R2<0, 0x43, 0, (outs GPR:$rd), (ins GPR:$rs1), "sltz $rd, $rs1">;
def SGTZ : RM_R2<0, 0x44, 0, (outs GPR:$rd), (ins GPR:$rs1), "sgtz $rd, $rs1">;
def SEQZ : RM_R2<0, 0x45, 0, (outs GPR:$rd), (ins GPR:$rs1), "seqz $rd, $rs1">;
def SNEZ : RM_R2<0, 0x46, 0, (outs GPR:$rd), (ins GPR:$rs1), "snez $rd, $rs1">;
def CSEL : RM_CSEL<(outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2, CReg:$cr), "csel $rd, $rs1, $rs2, $cr">;
def CMOV : RM_CMOV<(outs GPR:$rd), (ins GPR:$rs1, CReg:$cr), "cmov $rd, $rs1, $cr">;
def ECALL : RM_SYS<2, 0, "ecall">;
def EBREAK : RM_SYS<2, 1, "ebreak">;
def WFI : RM_SYS<2, 2, "wfi">;
let hasSideEffects = 1 in {
def FENCE : RM_SYS<2, 3, "fence">;
def FENCE_I : RM_SYS<2, 4, "fence.i">;
}
def PAUSE : RM_SYS<2, 5, "pause">;
def RDCYCLE : RM_SYS<2, 6, "rdcycle">;
def RDTIME : RM_SYS<2, 7, "rdtime">;
def LBX : RM_R3Load<0, 0x60, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "lbx $rd, $rs1, $rs2">;
def LBUX : RM_R3Load<0, 0x61, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "lbux $rd, $rs1, $rs2">;
def LHX : RM_R3Load<0, 0x62, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "lhx $rd, $rs1, $rs2">;
def LHUX : RM_R3Load<0, 0x63, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "lhux $rd, $rs1, $rs2">;
def LWX : RM_R3Load<0, 0x64, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "lwx $rd, $rs1, $rs2">;
def LWUX : RM_R3Load<0, 0x65, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "lwux $rd, $rs1, $rs2">;
def LDX : RM_R3Load<0, 0x66, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "ldx $rd, $rs1, $rs2">;
// 索引存储：被存的值是**输入**（store 没有结果）。以前这里写成 (outs GPR:$rd)，
// 汇编器按 asm 串仍能正确编码，但一旦由选择器生成机器指令，操作数 0 就被当成
// 定义——store 会读一个没写过的寄存器，直接改坏内存。
def SBX : RM_R3Store<0, 0x67, 0, (outs), (ins GPR:$rs1, GPR:$rs2, GPR:$rd), "sbx $rd, $rs1, $rs2">;
def SHX : RM_R3Store<0, 0x68, 0, (outs), (ins GPR:$rs1, GPR:$rs2, GPR:$rd), "shx $rd, $rs1, $rs2">;
def SWX : RM_R3Store<0, 0x69, 0, (outs), (ins GPR:$rs1, GPR:$rs2, GPR:$rd), "swx $rd, $rs1, $rs2">;
def SDX : RM_R3Store<0, 0x6A, 0, (outs), (ins GPR:$rs1, GPR:$rs2, GPR:$rd), "sdx $rd, $rs1, $rs2">;
// atomic RMW：读改写，带内存副作用（atomic 节点需要 chain）。
let mayLoad = 1, mayStore = 1 in {
def AMOADD_D : RM_R3Mem<0, 0x80, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoadd.d $rd, $rs2, (${rs1})">;
def AMOADD_W : RM_R3Mem<0, 0x81, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoadd.w $rd, $rs2, (${rs1})">;
def AMOSWAP_D : RM_R3Mem<0, 0x82, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoswap.d $rd, $rs2, (${rs1})">;
def AMOSWAP_W : RM_R3Mem<0, 0x83, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoswap.w $rd, $rs2, (${rs1})">;
def AMOAND_D : RM_R3Mem<0, 0x84, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoand.d $rd, $rs2, (${rs1})">;
def AMOAND_W : RM_R3Mem<0, 0x85, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoand.w $rd, $rs2, (${rs1})">;
def AMOOR_D : RM_R3Mem<0, 0x86, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoor.d $rd, $rs2, (${rs1})">;
def AMOOR_W : RM_R3Mem<0, 0x87, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoor.w $rd, $rs2, (${rs1})">;
def AMOXOR_D : RM_R3Mem<0, 0x88, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoxor.d $rd, $rs2, (${rs1})">;
def AMOXOR_W : RM_R3Mem<0, 0x89, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amoxor.w $rd, $rs2, (${rs1})">;
def AMOMIN_D : RM_R3Mem<0, 0x8A, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amomin.d $rd, $rs2, (${rs1})">;
def AMOMIN_W : RM_R3Mem<0, 0x8B, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amomin.w $rd, $rs2, (${rs1})">;
def AMOMAX_D : RM_R3Mem<0, 0x8C, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amomax.d $rd, $rs2, (${rs1})">;
def AMOMAX_W : RM_R3Mem<0, 0x8D, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amomax.w $rd, $rs2, (${rs1})">;
def AMOMINU_D : RM_R3Mem<0, 0x8E, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amominu.d $rd, $rs2, (${rs1})">;
def AMOMINU_W : RM_R3Mem<0, 0x8F, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amominu.w $rd, $rs2, (${rs1})">;
def AMOMAXU_D : RM_R3Mem<0, 0x90, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amomaxu.d $rd, $rs2, (${rs1})">;
def AMOMAXU_W : RM_R3Mem<0, 0x91, 0, (outs GPR:$rd), (ins GPR:$rs2, GPR:$rs1), "amomaxu.w $rd, $rs2, (${rs1})">;
}
// CAS 的 rd 是"期望值输入 / 旧值输出"：用 Constraints 把输出 $rd_wb 和输入 $rd
// 绑成同一寄存器（与 RISCV Zacas 的 AMOCAS 同款写法）。汇编语法不变：
// cas.d rd, rs2, (rs1)。选择器把 ATOMIC_CMP_SWAP 选成 (cmp, swap, ptr)，
// 结果的 rd 就是旧值。
def CAS_D : RM_R3Mem<0, 0x92, 0, (outs GPR:$rd_wb), (ins GPR:$rd, GPR:$rs2, GPR:$rs1), "cas.d $rd, $rs2, (${rs1})"> {
  let Constraints = "$rd_wb = $rd";
}
def CAS_W : RM_R3Mem<0, 0x93, 0, (outs GPR:$rd_wb), (ins GPR:$rd, GPR:$rs2, GPR:$rs1), "cas.w $rd, $rs2, (${rs1})"> {
  let Constraints = "$rd_wb = $rd";
}
def LDP : RM_LOAD<0x7, (outs GPR:$rd), (ins memimm8:$imm, GPR:$rs1), "ldp $rd, ${imm}(${rs1})">;
def STP : RM_STORE<0xC, (ins memimm8:$imm, GPR:$rs1, GPR:$rd), "stp $rd, ${imm}(${rs1})">;
def FADD_S : RM_R3<1, 0x0, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fadd.s $rd, $rs1, $rs2">;
def FSUB_S : RM_R3<1, 0x1, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsub.s $rd, $rs1, $rs2">;
def FMUL_S : RM_R3<1, 0x2, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmul.s $rd, $rs1, $rs2">;
def FDIV_S : RM_R3<1, 0x3, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fdiv.s $rd, $rs1, $rs2">;
def FMIN_S : RM_R3<1, 0x5, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmin.s $rd, $rs1, $rs2">;
def FMAX_S : RM_R3<1, 0x6, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmax.s $rd, $rs1, $rs2">;
def FSGNJ_S : RM_R3<1, 0x10, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnj.s $rd, $rs1, $rs2">;
def FSGNJN_S : RM_R3<1, 0x11, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjn.s $rd, $rs1, $rs2">;
def FSGNJX_S : RM_R3<1, 0x12, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjx.s $rd, $rs1, $rs2">;
def FSQRT_S : RM_R2<1, 0x13, 0, (outs GPR:$rd), (ins GPR:$rs1), "fsqrt.s $rd, $rs1">;
def FADD_D : RM_R3<1, 0x0, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fadd.d $rd, $rs1, $rs2">;
def FSUB_D : RM_R3<1, 0x1, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsub.d $rd, $rs1, $rs2">;
def FMUL_D : RM_R3<1, 0x2, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmul.d $rd, $rs1, $rs2">;
def FDIV_D : RM_R3<1, 0x3, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fdiv.d $rd, $rs1, $rs2">;
def FMIN_D : RM_R3<1, 0x5, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmin.d $rd, $rs1, $rs2">;
def FMAX_D : RM_R3<1, 0x6, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmax.d $rd, $rs1, $rs2">;
def FSGNJ_D : RM_R3<1, 0x10, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnj.d $rd, $rs1, $rs2">;
def FSGNJN_D : RM_R3<1, 0x11, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjn.d $rd, $rs1, $rs2">;
def FSGNJX_D : RM_R3<1, 0x12, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjx.d $rd, $rs1, $rs2">;
def FSQRT_D : RM_R2<1, 0x13, 1, (outs GPR:$rd), (ins GPR:$rs1), "fsqrt.d $rd, $rs1">;
def FADD_H : RM_R3<1, 0x0, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fadd.h $rd, $rs1, $rs2">;
def FSUB_H : RM_R3<1, 0x1, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsub.h $rd, $rs1, $rs2">;
def FMUL_H : RM_R3<1, 0x2, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmul.h $rd, $rs1, $rs2">;
def FDIV_H : RM_R3<1, 0x3, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fdiv.h $rd, $rs1, $rs2">;
def FMIN_H : RM_R3<1, 0x5, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmin.h $rd, $rs1, $rs2">;
def FMAX_H : RM_R3<1, 0x6, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmax.h $rd, $rs1, $rs2">;
def FSGNJ_H : RM_R3<1, 0x10, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnj.h $rd, $rs1, $rs2">;
def FSGNJN_H : RM_R3<1, 0x11, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjn.h $rd, $rs1, $rs2">;
def FSGNJX_H : RM_R3<1, 0x12, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjx.h $rd, $rs1, $rs2">;
def FSQRT_H : RM_R2<1, 0x13, 2, (outs GPR:$rd), (ins GPR:$rs1), "fsqrt.h $rd, $rs1">;
def FADD_BF : RM_R3<1, 0x0, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fadd.bf $rd, $rs1, $rs2">;
def FSUB_BF : RM_R3<1, 0x1, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsub.bf $rd, $rs1, $rs2">;
def FMUL_BF : RM_R3<1, 0x2, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmul.bf $rd, $rs1, $rs2">;
def FDIV_BF : RM_R3<1, 0x3, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fdiv.bf $rd, $rs1, $rs2">;
def FMIN_BF : RM_R3<1, 0x5, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmin.bf $rd, $rs1, $rs2">;
def FMAX_BF : RM_R3<1, 0x6, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmax.bf $rd, $rs1, $rs2">;
def FSGNJ_BF : RM_R3<1, 0x10, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnj.bf $rd, $rs1, $rs2">;
def FSGNJN_BF : RM_R3<1, 0x11, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjn.bf $rd, $rs1, $rs2">;
def FSGNJX_BF : RM_R3<1, 0x12, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fsgnjx.bf $rd, $rs1, $rs2">;
def FSQRT_BF : RM_R2<1, 0x13, 3, (outs GPR:$rd), (ins GPR:$rs1), "fsqrt.bf $rd, $rs1">;
def FMADD_S : RM_R3<1, 0x40, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmadd.s $rd, $rs1, $rs2">;
def FMSUB_S : RM_R3<1, 0x41, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmsub.s $rd, $rs1, $rs2">;
def FNMADD_S : RM_R3<1, 0x42, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmadd.s $rd, $rs1, $rs2">;
def FNMSUB_S : RM_R3<1, 0x43, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmsub.s $rd, $rs1, $rs2">;
def FMADD_D : RM_R3<1, 0x40, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmadd.d $rd, $rs1, $rs2">;
def FMSUB_D : RM_R3<1, 0x41, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmsub.d $rd, $rs1, $rs2">;
def FNMADD_D : RM_R3<1, 0x42, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmadd.d $rd, $rs1, $rs2">;
def FNMSUB_D : RM_R3<1, 0x43, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmsub.d $rd, $rs1, $rs2">;
def FMADD_H : RM_R3<1, 0x40, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmadd.h $rd, $rs1, $rs2">;
def FMSUB_H : RM_R3<1, 0x41, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmsub.h $rd, $rs1, $rs2">;
def FNMADD_H : RM_R3<1, 0x42, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmadd.h $rd, $rs1, $rs2">;
def FNMSUB_H : RM_R3<1, 0x43, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmsub.h $rd, $rs1, $rs2">;
def FMADD_BF : RM_R3<1, 0x40, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmadd.bf $rd, $rs1, $rs2">;
def FMSUB_BF : RM_R3<1, 0x41, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fmsub.bf $rd, $rs1, $rs2">;
def FNMADD_BF : RM_R3<1, 0x42, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmadd.bf $rd, $rs1, $rs2">;
def FNMSUB_BF : RM_R3<1, 0x43, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fnmsub.bf $rd, $rs1, $rs2">;
def FEQ_S : RM_R3<1, 0x80, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "feq.s $rd, $rs1, $rs2">;
def FLT_S : RM_R3<1, 0x81, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "flt.s $rd, $rs1, $rs2">;
def FLE_S : RM_R3<1, 0x82, 0, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fle.s $rd, $rs1, $rs2">;
def FEQ_D : RM_R3<1, 0x80, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "feq.d $rd, $rs1, $rs2">;
def FLT_D : RM_R3<1, 0x81, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "flt.d $rd, $rs1, $rs2">;
def FLE_D : RM_R3<1, 0x82, 1, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fle.d $rd, $rs1, $rs2">;
def FEQ_H : RM_R3<1, 0x80, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "feq.h $rd, $rs1, $rs2">;
def FLT_H : RM_R3<1, 0x81, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "flt.h $rd, $rs1, $rs2">;
def FLE_H : RM_R3<1, 0x82, 2, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fle.h $rd, $rs1, $rs2">;
def FEQ_BF : RM_R3<1, 0x80, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "feq.bf $rd, $rs1, $rs2">;
def FLT_BF : RM_R3<1, 0x81, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "flt.bf $rd, $rs1, $rs2">;
def FLE_BF : RM_R3<1, 0x82, 3, (outs GPR:$rd), (ins GPR:$rs1, GPR:$rs2), "fle.bf $rd, $rs1, $rs2">;
def FCVT_D_S : RM_R2<1, 0xC0, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.s $rd, $rs1">;
def FCVT_H_S : RM_R2<1, 0xC1, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.s $rd, $rs1">;
def FCVT_BF_S : RM_R2<1, 0xC2, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.s $rd, $rs1">;
def FCVT_E4M3_S : RM_R2<1, 0xC3, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e4m3.s $rd, $rs1">;
def FCVT_E5M2_S : RM_R2<1, 0xC4, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e5m2.s $rd, $rs1">;
def FCVT_UE5M3_S : RM_R2<1, 0xC5, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.ue5m3.s $rd, $rs1">;
def FCVT_S_D : RM_R2<1, 0xC6, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.d $rd, $rs1">;
def FCVT_H_D : RM_R2<1, 0xC7, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.d $rd, $rs1">;
def FCVT_BF_D : RM_R2<1, 0xC8, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.d $rd, $rs1">;
def FCVT_E4M3_D : RM_R2<1, 0xC9, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e4m3.d $rd, $rs1">;
def FCVT_E5M2_D : RM_R2<1, 0xCA, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e5m2.d $rd, $rs1">;
def FCVT_UE5M3_D : RM_R2<1, 0xCB, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.ue5m3.d $rd, $rs1">;
def FCVT_S_H : RM_R2<1, 0xCC, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.h $rd, $rs1">;
def FCVT_D_H : RM_R2<1, 0xCD, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.h $rd, $rs1">;
def FCVT_BF_H : RM_R2<1, 0xCE, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.h $rd, $rs1">;
def FCVT_E4M3_H : RM_R2<1, 0xCF, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e4m3.h $rd, $rs1">;
def FCVT_E5M2_H : RM_R2<1, 0xD0, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e5m2.h $rd, $rs1">;
def FCVT_UE5M3_H : RM_R2<1, 0xD1, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.ue5m3.h $rd, $rs1">;
def FCVT_S_BF : RM_R2<1, 0xD2, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.bf $rd, $rs1">;
def FCVT_D_BF : RM_R2<1, 0xD3, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.bf $rd, $rs1">;
def FCVT_H_BF : RM_R2<1, 0xD4, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.bf $rd, $rs1">;
def FCVT_E4M3_BF : RM_R2<1, 0xD5, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e4m3.bf $rd, $rs1">;
def FCVT_E5M2_BF : RM_R2<1, 0xD6, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e5m2.bf $rd, $rs1">;
def FCVT_UE5M3_BF : RM_R2<1, 0xD7, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.ue5m3.bf $rd, $rs1">;
def FCVT_S_E4M3 : RM_R2<1, 0xD8, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.e4m3 $rd, $rs1">;
def FCVT_D_E4M3 : RM_R2<1, 0xD9, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.e4m3 $rd, $rs1">;
def FCVT_H_E4M3 : RM_R2<1, 0xDA, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.e4m3 $rd, $rs1">;
def FCVT_BF_E4M3 : RM_R2<1, 0xDB, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.e4m3 $rd, $rs1">;
def FCVT_E5M2_E4M3 : RM_R2<1, 0xDC, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e5m2.e4m3 $rd, $rs1">;
def FCVT_UE5M3_E4M3 : RM_R2<1, 0xDD, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.ue5m3.e4m3 $rd, $rs1">;
def FCVT_S_E5M2 : RM_R2<1, 0xDE, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.e5m2 $rd, $rs1">;
def FCVT_D_E5M2 : RM_R2<1, 0xDF, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.e5m2 $rd, $rs1">;
def FCVT_H_E5M2 : RM_R2<1, 0xE0, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.e5m2 $rd, $rs1">;
def FCVT_BF_E5M2 : RM_R2<1, 0xE1, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.e5m2 $rd, $rs1">;
def FCVT_E4M3_E5M2 : RM_R2<1, 0xE2, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e4m3.e5m2 $rd, $rs1">;
def FCVT_UE5M3_E5M2 : RM_R2<1, 0xE3, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.ue5m3.e5m2 $rd, $rs1">;
def FCVT_S_UE5M3 : RM_R2<1, 0xE4, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.ue5m3 $rd, $rs1">;
def FCVT_D_UE5M3 : RM_R2<1, 0xE5, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.ue5m3 $rd, $rs1">;
def FCVT_H_UE5M3 : RM_R2<1, 0xE6, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.ue5m3 $rd, $rs1">;
def FCVT_BF_UE5M3 : RM_R2<1, 0xE7, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.ue5m3 $rd, $rs1">;
def FCVT_E4M3_UE5M3 : RM_R2<1, 0xE8, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e4m3.ue5m3 $rd, $rs1">;
def FCVT_E5M2_UE5M3 : RM_R2<1, 0xE9, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.e5m2.ue5m3 $rd, $rs1">;
def FCVT_S_W : RM_R2<1, 0xF0, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.w $rd, $rs1">;
def FCVT_W_S : RM_R2<1, 0x88, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.w.s $rd, $rs1">;
def FCVT_S_WU : RM_R2<1, 0xF1, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.wu $rd, $rs1">;
def FCVT_WU_S : RM_R2<1, 0x89, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.wu.s $rd, $rs1">;
def FCVT_S_L : RM_R2<1, 0xF2, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.l $rd, $rs1">;
def FCVT_L_S : RM_R2<1, 0x8A, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.l.s $rd, $rs1">;
def FCVT_S_LU : RM_R2<1, 0xF3, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.s.lu $rd, $rs1">;
def FCVT_LU_S : RM_R2<1, 0x8B, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.lu.s $rd, $rs1">;
def FCVT_D_W : RM_R2<1, 0xF4, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.w $rd, $rs1">;
def FCVT_W_D : RM_R2<1, 0x8C, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.w.d $rd, $rs1">;
def FCVT_D_WU : RM_R2<1, 0xF5, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.wu $rd, $rs1">;
def FCVT_WU_D : RM_R2<1, 0x8D, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.wu.d $rd, $rs1">;
def FCVT_D_L : RM_R2<1, 0xF6, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.l $rd, $rs1">;
def FCVT_L_D : RM_R2<1, 0x8E, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.l.d $rd, $rs1">;
def FCVT_D_LU : RM_R2<1, 0xF7, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.d.lu $rd, $rs1">;
def FCVT_LU_D : RM_R2<1, 0x8F, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.lu.d $rd, $rs1">;
def FCVT_H_W : RM_R2<1, 0xF8, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.w $rd, $rs1">;
def FCVT_W_H : RM_R2<1, 0x90, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.w.h $rd, $rs1">;
def FCVT_H_WU : RM_R2<1, 0xF9, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.wu $rd, $rs1">;
def FCVT_WU_H : RM_R2<1, 0x91, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.wu.h $rd, $rs1">;
def FCVT_H_L : RM_R2<1, 0xFA, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.l $rd, $rs1">;
def FCVT_L_H : RM_R2<1, 0x92, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.l.h $rd, $rs1">;
def FCVT_H_LU : RM_R2<1, 0xFB, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.h.lu $rd, $rs1">;
def FCVT_LU_H : RM_R2<1, 0x93, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.lu.h $rd, $rs1">;
def FCVT_BF_W : RM_R2<1, 0xFC, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.w $rd, $rs1">;
def FCVT_W_BF : RM_R2<1, 0x94, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.w.bf $rd, $rs1">;
def FCVT_BF_WU : RM_R2<1, 0xFD, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.wu $rd, $rs1">;
def FCVT_WU_BF : RM_R2<1, 0x95, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.wu.bf $rd, $rs1">;
def FCVT_BF_L : RM_R2<1, 0xFE, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.l $rd, $rs1">;
def FCVT_L_BF : RM_R2<1, 0x96, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.l.bf $rd, $rs1">;
def FCVT_BF_LU : RM_R2<1, 0xFF, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.bf.lu $rd, $rs1">;
def FCVT_LU_BF : RM_R2<1, 0x97, 0, (outs GPR:$rd), (ins GPR:$rs1), "fcvt.lu.bf $rd, $rs1">;
def FCLASS_S : RM_R2<1, 0xEA, 0, (outs GPR:$rd), (ins GPR:$rs1), "fclass.s $rd, $rs1">;
def FCLASS_D : RM_R2<1, 0xEB, 0, (outs GPR:$rd), (ins GPR:$rs1), "fclass.d $rd, $rs1">;
def FCLASS_H : RM_R2<1, 0xEC, 0, (outs GPR:$rd), (ins GPR:$rs1), "fclass.h $rd, $rs1">;
def FCLASS_BF : RM_R2<1, 0xED, 0, (outs GPR:$rd), (ins GPR:$rs1), "fclass.bf $rd, $rs1">;
def ADDI : RM_I<0x0, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "addi $rd, $rs1, $imm">;
def ANDI : RM_I<0xA, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "andi $rd, $rs1, $imm">;
def ORI : RM_I<0xB, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "ori $rd, $rs1, $imm">;
def XORI : RM_I<0xC, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "xori $rd, $rs1, $imm">;
def SLTI : RM_I<0xE, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "slti $rd, $rs1, $imm">;
def SLTIU : RM_I<0xF, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "sltiu $rd, $rs1, $imm">;
def ADDIW : RM_I<0x1, (outs GPR:$rd), (ins GPR:$rs1, simm11:$imm), "addiw $rd, $rs1, $imm">;
def LB : RM_LOAD<0x0, (outs GPR:$rd), (ins memimm1:$imm, GPR:$rs1), "lb $rd, ${imm}(${rs1})">;
def LBU : RM_LOAD<0x1, (outs GPR:$rd), (ins memimm1:$imm, GPR:$rs1), "lbu $rd, ${imm}(${rs1})">;
def LH : RM_LOAD<0x2, (outs GPR:$rd), (ins memimm2:$imm, GPR:$rs1), "lh $rd, ${imm}(${rs1})">;
def LHU : RM_LOAD<0x3, (outs GPR:$rd), (ins memimm2:$imm, GPR:$rs1), "lhu $rd, ${imm}(${rs1})">;
def LW : RM_LOAD<0x4, (outs GPR:$rd), (ins memimm4:$imm, GPR:$rs1), "lw $rd, ${imm}(${rs1})">;
def LWU : RM_LOAD<0x5, (outs GPR:$rd), (ins memimm4:$imm, GPR:$rs1), "lwu $rd, ${imm}(${rs1})">;
def LD : RM_LOAD<0x6, (outs GPR:$rd), (ins memimm8:$imm, GPR:$rs1), "ld $rd, ${imm}(${rs1})">;
def SB : RM_STORE<0x8, (ins memimm1:$imm, GPR:$rs1, GPR:$rd), "sb $rd, ${imm}(${rs1})">;
def SH : RM_STORE<0x9, (ins memimm2:$imm, GPR:$rs1, GPR:$rd), "sh $rd, ${imm}(${rs1})">;
def SW : RM_STORE<0xA, (ins memimm4:$imm, GPR:$rs1, GPR:$rd), "sw $rd, ${imm}(${rs1})">;
def SD : RM_STORE<0xB, (ins memimm8:$imm, GPR:$rs1, GPR:$rd), "sd $rd, ${imm}(${rs1})">;
// Volatile load/store variants: same encoding/asmstring, but hasSideEffects=1
// so MachineLICM / CSE / scheduling cannot touch them. Selected only for
// volatile MemSDNodes; MC lowering maps them to the ordinary opcode.
def LB_V  : RM_LOAD_V<0x0, (outs GPR:$rd), (ins memimm1:$imm, GPR:$rs1), "lb $rd, ${imm}(${rs1})">;
def LBU_V : RM_LOAD_V<0x1, (outs GPR:$rd), (ins memimm1:$imm, GPR:$rs1), "lbu $rd, ${imm}(${rs1})">;
def LH_V  : RM_LOAD_V<0x2, (outs GPR:$rd), (ins memimm2:$imm, GPR:$rs1), "lh $rd, ${imm}(${rs1})">;
def LHU_V : RM_LOAD_V<0x3, (outs GPR:$rd), (ins memimm2:$imm, GPR:$rs1), "lhu $rd, ${imm}(${rs1})">;
def LW_V  : RM_LOAD_V<0x4, (outs GPR:$rd), (ins memimm4:$imm, GPR:$rs1), "lw $rd, ${imm}(${rs1})">;
def LWU_V : RM_LOAD_V<0x5, (outs GPR:$rd), (ins memimm4:$imm, GPR:$rs1), "lwu $rd, ${imm}(${rs1})">;
def LD_V  : RM_LOAD_V<0x6, (outs GPR:$rd), (ins memimm8:$imm, GPR:$rs1), "ld $rd, ${imm}(${rs1})">;
def SB_V  : RM_STORE_V<0x8, (ins memimm1:$imm, GPR:$rs1, GPR:$rd), "sb $rd, ${imm}(${rs1})">;
def SH_V  : RM_STORE_V<0x9, (ins memimm2:$imm, GPR:$rs1, GPR:$rd), "sh $rd, ${imm}(${rs1})">;
def SW_V  : RM_STORE_V<0xA, (ins memimm4:$imm, GPR:$rs1, GPR:$rd), "sw $rd, ${imm}(${rs1})">;
def SD_V  : RM_STORE_V<0xB, (ins memimm8:$imm, GPR:$rs1, GPR:$rd), "sd $rd, ${imm}(${rs1})">;
def CSRRW : RM_CSR<0, (outs GPR:$rd), (ins csr12:$csr, GPR:$rs1), "csrrw $rd, $csr, $rs1">;
def CSRRS : RM_CSR<2, (outs GPR:$rd), (ins csr12:$csr, GPR:$rs1), "csrrs $rd, $csr, $rs1">;
def CSRRC : RM_CSR<4, (outs GPR:$rd), (ins csr12:$csr, GPR:$rs1), "csrrc $rd, $csr, $rs1">;
def CSRRWI : RM_CSR<1, (outs GPR:$rd), (ins csr12:$csr, zimm6:$rs1), "csrrwi $rd, $csr, $rs1">;
def CSRRSI : RM_CSR<3, (outs GPR:$rd), (ins csr12:$csr, zimm6:$rs1), "csrrsi $rd, $csr, $rs1">;
def CSRRCI : RM_CSR<5, (outs GPR:$rd), (ins csr12:$csr, zimm6:$rs1), "csrrci $rd, $csr, $rs1">;
def BEQ : RM_B2<0x0, (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), "beq $rs1, $rs2, $off12">;
def BNE : RM_B2<0x1, (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), "bne $rs1, $rs2, $off12">;
def BLT : RM_B2<0x2, (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), "blt $rs1, $rs2, $off12">;
def BGE : RM_B2<0x3, (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), "bge $rs1, $rs2, $off12">;
def BLTU : RM_B2<0x4, (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), "bltu $rs1, $rs2, $off12">;
def BGEU : RM_B2<0x5, (outs), (ins GPR:$rs1, GPR:$rs2, off12:$off12), "bgeu $rs1, $rs2, $off12">;
def BEQZ : RM_B1<0x6, (outs), (ins GPR:$rs1, off12:$off12), "beqz $rs1, $off12">;
def BNEZ : RM_B1<0x7, (outs), (ins GPR:$rs1, off12:$off12), "bnez $rs1, $off12">;
def BLTZ : RM_B1<0x8, (outs), (ins GPR:$rs1, off12:$off12), "bltz $rs1, $off12">;
def BGEZ : RM_B1<0x9, (outs), (ins GPR:$rs1, off12:$off12), "bgez $rs1, $off12">;
def BLEZ : RM_B1<0xA, (outs), (ins GPR:$rs1, off12:$off12), "blez $rs1, $off12">;
def BGTZ : RM_B1<0xB, (outs), (ins GPR:$rs1, off12:$off12), "bgtz $rs1, $off12">;
def JAL : RM_JAL<(outs GPR:$rd), (ins off21:$off21), "jal $rd, $off21">;
def JALR : RM_JALR<(outs GPR:$rd), (ins GPR:$rs1, simm15:$imm), "jalr $rd, $rs1, $imm">;
def TBZ : RM_BT<0xC, (outs), (ins GPR:$rs1, uimm6:$bitpos, off12:$off12), "tbz $rs1, $bitpos, $off12">;
def TBNZ : RM_BT<0xD, (outs), (ins GPR:$rs1, uimm6:$bitpos, off12:$off12), "tbnz $rs1, $bitpos, $off12">;
def LU12I : RM_U<0, (outs GPR:$rd), (ins uimm18:$imm18), "lu12i $rd, $imm18">;
def AUIPC : RM_U<1, (outs GPR:$rd), (ins uimm18:$imm18), "auipc $rd, $imm18">;
def CSELI : RM_CSELI<(outs GPR:$rd), (ins GPR:$rs1, uimm7:$imm, CReg:$cr), "cseli $rd, $rs1, $imm, $cr">;

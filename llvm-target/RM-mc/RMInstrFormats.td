//===- RMInstrFormats.td - RM Instruction Formats ----------*- tablegen -*-===//

class InstRM<bits<7> major, dag outs, dag ins, string asmstr>
    : Instruction {
  field bits<32> Inst;
  let Size = 4;
  let Namespace = "RM";
  let DecoderNamespace = "RM";
  let Inst{6-0} = major;
  dag OutOperandList = outs;
  dag InOperandList = ins;
  let AsmString = asmstr;
  let Pattern = [];
}

// 三个寄存器：rd = rs1 op rs2
class RM_R3<bits<7> major, bits<7> funct, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<6> rs2;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = rs2;
  let Inst{13-7} = funct;
}

// 两操作数（单目 / fcvt / fmv）：rd = op rs1，rs2 固定 0
class RM_R2<bits<7> major, bits<7> funct, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = 0;
  let Inst{13-7} = funct;
}

// 条件选择：csel rd, rs1, rs2, cN
class RM_CSEL<bits<2> inv, dag outs, dag ins, string asmstr>
    : InstRM<0x03, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<6> rs2; bits<4> cr;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = rs2;
  let Inst{13-10} = cr;
  let Inst{9-8} = inv;
  let Inst{7} = 0;
}

// cmov rd, rs1, cN
class RM_CMOV<bits<2> inv, dag outs, dag ins, string asmstr>
    : InstRM<0x03, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<4> cr;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = 0;
  let Inst{13-10} = cr;
  let Inst{9-8} = inv;
  let Inst{7} = 1;
}

// 立即数 ALU：rd = rs1 op imm12
class RM_I<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<12> imm12;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-8} = imm12;
}

// cseli rd, rs1, imm8, cN
class RM_CSELI<dag outs, dag ins, string asmstr>
    : InstRM<0x052, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<8> imm8; bits<4> cr;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-16} = cr;
  let Inst{15-8} = imm8;
}

// U 格式
class RM_U<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<19> imm19;
  let Inst{31-26} = rd;
  let Inst{25-7} = imm19;
}

// B2：两个源寄存器 + 13 位分支偏移（按 4 字节缩放）
class RM_B2<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  bits<6> rs1; bits<6> rs2; bits<13> off13;
  let Inst{31-26} = rs1;
  let Inst{25-20} = rs2;
  let Inst{19-7} = off13;
}

// B1：一个源寄存器 + 19 位分支偏移（按 4 字节缩放）
class RM_B1<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  bits<6> rs; bits<19> off19;
  let Inst{31-26} = rs;
  let Inst{25-7} = off19;
}

// J：25 位分支偏移（按 4 字节缩放）
class RM_J<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  bits<25> off25;
  let Inst{31-7} = off25;
}


// 成对访存：ldp/stp rd, imm13(base)，imm13 以 8 字节缩放
class RM_P<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<13> imm13;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-7} = imm13;
}

// 移位/位立即数：rs2 字段放 6 位 shamt
class RM_SHIFTI<bits<7> major, bits<7> funct, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<6> shamt;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = shamt;
  let Inst{13-7} = funct;
}

// AMO/CAS：rd, rs2(值), rs1(地址)
class RM_AMO<bits<7> major, bits<7> funct, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<6> rs2;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-14} = rs2;
  let Inst{13-7} = funct;
}

// I 格式单寄存器（frcsr / frrm 等）
class RM_I1<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd;
  let Inst{31-26} = rd;
}

// jirl rd, rs1, imm13
class RM_JIRL<dag outs, dag ins, string asmstr>
    : InstRM<0x6a, outs, ins, asmstr> {
  let isCall = 1;
  let isBarrier = 1;
  let Uses = [R16];
  let Defs = [R16];
  bits<6> rd; bits<6> rs1; bits<13> off13;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-7} = off13;
}

// tbz/tbnz rs, bit, off13
class RM_BT<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rs; bits<6> bitpos; bits<13> off13;
  let Inst{31-26} = rs;
  let Inst{25-20} = bitpos;
  let Inst{19-7} = off13;
}

// movz/movk rd, imm16, lslN
class RM_MZ<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<16> imm16; bits<2> sh;
  let Inst{31-26} = rd;
  let Inst{25-10} = imm16;
  let Inst{9-8} = sh;
}
//====--------------------------------------------------------------------===//
// CodeGen 伪指令
//====--------------------------------------------------------------------===//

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

// 存储指令：rd 字段是"被存的值"（输入），不是目的寄存器
class RM_IStore<bits<7> major, dag ins, string asmstr>
    : InstRM<major, (outs), ins, asmstr> {
  bits<6> rd; bits<12> imm12; bits<6> rs1;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-8} = imm12;
}

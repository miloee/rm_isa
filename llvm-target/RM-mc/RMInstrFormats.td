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
class RM_CSEL<bit inv, dag outs, dag ins, string asmstr>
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
class RM_CMOV<bit inv, dag outs, dag ins, string asmstr>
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
  bits<6> rs1; bits<6> rs2; bits<13> off13;
  let Inst{31-26} = rs1;
  let Inst{25-20} = rs2;
  let Inst{19-7} = off13;
}

// B1：一个源寄存器 + 19 位分支偏移（按 4 字节缩放）
class RM_B1<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rs; bits<19> off19;
  let Inst{31-26} = rs;
  let Inst{25-7} = off19;
}

// J：25 位分支偏移（按 4 字节缩放）
class RM_J<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<25> off25;
  let Inst{31-7} = off25;
}

// SYS：无操作数系统指令
class RM_SYS<bits<7> funct>
    : InstRM<0x04, (outs), (ins), NAME) {
  let Inst{13-7} = funct;
  bits<7> Major = 0x04;
}

// 成对访存：ldp/stp rd, imm13(base)，imm13 以 8 字节缩放
class RM_P<bits<7> major, dag outs, dag ins, string asmstr>
    : InstRM<major, outs, ins, asmstr> {
  bits<6> rd; bits<6> rs1; bits<13> imm13;
  let Inst{31-26} = rd;
  let Inst{25-20} = rs1;
  let Inst{19-7} = imm13;
}

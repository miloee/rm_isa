//===- RMRelocInstrInfo.td - RM M4 address-materialisation --*- tablegen -*-===//
//
// Symbol address materialisation for the RM ELF backend (M4).
//
// The ISA can only form a full address from an 18-bit page plus 11-bit signed
// addends, so the backend always emits the fixed three-instruction sequence
//
//   auipc rd, hi          (R_RM_PCREL_ADDR relocation on this instruction)
//   addi  rd, rd, lo1
//   addi  rd, rd, lo2     (or "bseti rd, rd, 10" when lo == 2047)
//
// The linker patches the three immediate fields from the single relocation on
// the auipc (see RMFixupKinds.h / lld/ELF/Arch/RM.cpp).
//
//===----------------------------------------------------------------------===//

// Operand of the codegen pseudo: a symbol address expression.
def ptraddr : Operand<iPTR> { let ParserMatchClass = ImmAsmOperand; }

// CodeGen pseudo, expanded by RMAsmPrinter::emitInstruction into the three
// instructions above.  Size = 12 so frame/scheduling estimates are correct.
//
// hasSideEffects = 0 是热循环的关键：地址物化是纯粹的"常量计算"（auipc + 2x
// addi 都只读 PC/自身，无内存/系统副作用）。不显式置 0 时，RM_Pseudo 的
// hasSideEffects 未定义，TableGen 的 guessInstructionProperties（RM 仍开着）
// 会保守地把它当成有副作用 —— MachineLICM 的 isSafeToMove 直接返回 false，
// 于是循环里每个基本块每轮都要重新物化一次 4 条指令。Dhrystone main 的
// 循环体每轮重复物化 ~7 次（28 条指令/轮），这是 main 相对 RV64GC 多出
// 56 条/轮的最大单一来源。
//
// 安全性：LA_CG 只 def 一个 GPR、只读符号立即数，不读/写内存，可安全地
// 提升、调度、DCE；重定位是整条伪指令级别（AsmPrinter 一次性展开成相邻的
// auipc+2xaddi），所以移动伪指令本身不会破坏"三条必须相邻"的约束。
def LA_CG : RM_Pseudo<(outs GPR:$rd), (ins ptraddr:$addr), []> {
  let Size = 12;
  let hasSideEffects = 0;
}

// TLS local-exec 地址物化伪指令，由 RMAsmPrinter 展开成
//   lu12i rd, <tprel> ; addi rd, rd, lo1 ; addi rd, rd, lo2 ; add rd, rd, tp
// 共 4 条指令（16 字节）。第一条 lu12i 带 R_RM_TLS_TPREL 重定位。
def TLS_LE_CG : RM_Pseudo<(outs GPR:$rd), (ins ptraddr:$addr), []> {
  let Size = 16;
  let hasSideEffects = 0;
}

// PIC 的 GOT 槽地址物化，AsmPrinter 展开成 auipc+addi（R_RM_GOT_PCREL）。
// 结果 = GOT 槽的地址；调用方再 ld 取出符号地址。
def GOT_CG : RM_Pseudo<(outs GPR:$rd), (ins ptraddr:$addr), []> {
  let Size = 8;
  let hasSideEffects = 0;
}

// TLS GD 的 GOT 槽对地址物化，AsmPrinter 展开成 auipc+addi（R_RM_TLS_GD_PCREL）。
def TLS_GD_CG : RM_Pseudo<(outs GPR:$rd), (ins ptraddr:$addr), []> {
  let Size = 8;
  let hasSideEffects = 0;
}

// TLS IE 的 GOT TP 偏移槽地址物化，AsmPrinter 展开成 auipc+addi（R_RM_TLS_IE_PCREL）。
def TLS_IE_CG : RM_Pseudo<(outs GPR:$rd), (ins ptraddr:$addr), []> {
  let Size = 8;
  let hasSideEffects = 0;
}

// Assembler pseudo, expanded by RMAsmParser::emitLa.
def LA : RM_AsmPseudo<(outs GPR:$rd), (ins imm32:$addr), "la $rd, $addr">;

//===- RMRelocInstrInfo.td - RM M4 address-materialisation --*- tablegen -*-===//
//
// Symbol address materialisation for the RM ELF backend (M4).
//
// The ISA can only form a full address from an 18-bit page plus 11-bit signed
// addends, so the backend always emits the fixed four-instruction sequence
//
//   auipc rd, hi          (R_RM_PCREL_ADDR relocation on this instruction)
//   addi  rd, rd, lo1
//   addi  rd, rd, lo2
//   addi  rd, rd, lo3
//
// The linker patches the four immediate fields from the single relocation on
// the auipc (see RMFixupKinds.h / lld/ELF/Arch/RM.cpp).
//
//===----------------------------------------------------------------------===//

// Operand of the codegen pseudo: a symbol address expression.
def ptraddr : Operand<iPTR> { let ParserMatchClass = ImmAsmOperand; }

// CodeGen pseudo, expanded by RMAsmPrinter::emitInstruction into the four
// instructions above.  Size = 16 so frame/scheduling estimates are correct.
def LA_CG : RM_Pseudo<(outs GPR:$rd), (ins ptraddr:$addr), []> {
  let Size = 16;
}

// Assembler pseudo, expanded by RMAsmParser::emitLa.
def LA : RM_AsmPseudo<(outs GPR:$rd), (ins imm32:$addr), "la $rd, $addr">;

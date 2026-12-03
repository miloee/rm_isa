#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter/AsmPrinter.cpp
sed -n '1421,1446p' "$S"
grep -n 'void AsmPrinter::emitCFIInstruction(const MCCFIInstruction' -A30 "$S" | head -35

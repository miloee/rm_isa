#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenAsmMatcher.inc
grep -o 'add[A-Za-z]*Operands(Inst' $f | sort -u | head
echo '--- Convert_Reg sample ---'
grep -n 'static void Convert__Reg1_0(' -A6 $f | head -12
echo '--- Convert_Imm sample ---'
grep -n 'static void Convert__Imm\|Convert_Imm' $f | head -3
grep -n 'addImmOperands' $f | head -3

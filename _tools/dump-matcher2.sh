#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenAsmMatcher.inc
grep -n 'imm12(\|(\$rs1)\|asmString' $f | head -5
echo '--- find LW entry in matcher ---'
grep -n '"lw"' $f | head -3
echo '--- match table around lw ---'
grep -n 'LW' $f | head -3
echo '--- look at convertToMCInst/operand token list ---'
grep -n 'getOperandList\|isMem' $f | head -10

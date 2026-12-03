#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenAsmMatcher.inc
grep -n 'validateOperandClass(Actual, Formal' $f | head -3
echo '--- STI member in MCTargetAsmParser ---'
grep -n 'MCSubtargetInfo' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCTargetAsmParser.h | head -8
echo '--- ImmAsmOperand defined where ---'
grep -rn 'Name = "Imm"' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/Target/Target.td /home/milo/rvv-alt/llvm-project/llvm/lib/Target/*/ 2>/dev/null | head -5

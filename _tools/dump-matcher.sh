#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenAsmMatcher.inc
ls -la $f
grep -o 'is[A-Za-z0-9_]*()' $f | sort -u | head -30
echo '--- parse methods ---'
grep -o 'parse[A-Za-z0-9_]*(OperandVector' $f | sort -u | head -20
echo '--- generated function names ---'
grep -n 'bool MatchInstructionImpl\|MatchClassKind\|MatchResult match' $f | head -10

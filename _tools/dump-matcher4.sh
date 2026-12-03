#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenAsmMatcher.inc
grep -n 'MatchRegisterName\|MatchRegisterAltName' $f | head -6
echo '--- header part ---'
sed -n '1,40p' $f

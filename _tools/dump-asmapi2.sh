#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCTargetAsmParser.h
grep -n 'MCTargetAsmParser' $f | head -8
echo '--- MatchRegisterName in whole MC header dir ---'
grep -rn 'MatchRegisterName' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/ | head -5

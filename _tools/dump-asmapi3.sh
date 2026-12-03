#!/bin/bash
grep -rn 'MatchRegisterName' /home/milo/rvv-alt/llvm-project/llvm/include/ /home/milo/rvv-alt/llvm-project/llvm/lib/MC/ | head -8
echo '--- MCAsmParserExtension members ---'
sed -n '1,80p' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCAsmParserExtension.h

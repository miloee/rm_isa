#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai/AsmParser/LanaiAsmParser.cpp
grep -n 'GenAsmMatcher\|GET_ASSEMBLER_HEADER\|GET_MATCHER_IMPLEMENTATION' $f
echo '--- context ---'
sed -n '35,60p' $f
echo '--- impl include context ---'
sed -n '1150,1175p' $f

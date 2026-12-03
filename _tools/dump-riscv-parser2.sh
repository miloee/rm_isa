#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/AsmParser
sed -n '/ParseStatus RISCVAsmParser::parseMemOpBaseReg/,/^}/p' RISCVAsmParser.cpp
echo '=== createToken uses ==='
grep -n 'createToken' RISCVAsmParser.cpp | head -10

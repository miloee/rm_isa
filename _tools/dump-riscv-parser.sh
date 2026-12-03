#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/AsmParser
grep -n 'LParen\|RParen\|parseMemOperand\|isGPRMem' RISCVAsmParser.cpp | head -20
echo '--- parseOperand head ---'
sed -n '/bool RISCVAsmParser::parseOperand/,/^}/p' RISCVAsmParser.cpp | head -60

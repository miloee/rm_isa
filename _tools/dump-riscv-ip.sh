#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc
echo '=== header ==='; sed -n '1,80p' RISCVInstPrinter.h
echo '=== cpp getMnemonic/printInst ==='; grep -n 'getMnemonic\|printInst\|printInstruction\|GET_INSTRINFO' RISCVInstPrinter.cpp | head -20
sed -n '/RISCVInstPrinter::printInst(/,/^}/p' RISCVInstPrinter.cpp | head -40
echo '=== includes ==='; head -40 RISCVInstPrinter.cpp

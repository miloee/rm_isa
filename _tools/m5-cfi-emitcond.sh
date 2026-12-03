#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter/AsmPrinter.cpp
grep -n 'isCFIInstruction\|emitCFIInstruction' -B8 -A6 "$S" | head -50
grep -n 'cfiStartProc' -B12 "$S" | head -30

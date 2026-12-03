#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter/AsmPrinter.cpp
grep -n 'getFunctionCFISectionType' -A30 "$S" | head -40

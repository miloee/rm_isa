#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter/AsmPrinter.cpp
sed -n '1390,1420p' "$S"

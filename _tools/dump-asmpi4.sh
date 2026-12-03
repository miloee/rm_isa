#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCTargetAsmParser.h
wc -l $f
sed -n '60,190p' $f

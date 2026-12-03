#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCTargetAsmParser.h
wc -l $f
sed -n '80,200p' $f

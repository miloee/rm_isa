#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCTargetAsmParser.h
sed -n '385,475p' $f

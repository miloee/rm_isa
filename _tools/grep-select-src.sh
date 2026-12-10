#!/bin/bash
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/RMISelLowering.cpp
ls -l $SRC
echo ===SELECT===
grep -n -A30 -B5 "ISD::SELECT" $SRC | head -120
echo ===CSEL===
grep -n -A10 -B5 "CSEL" $SRC | head -80

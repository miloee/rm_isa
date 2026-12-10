#!/bin/bash
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp
sed -n "1235,1270p" "$SRC"
echo ===BITCAST===
grep -n -A12 "ISD::BITCAST" "$SRC" | head -50

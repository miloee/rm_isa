#!/bin/bash
for SRC in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp; do
  echo ===$SRC===
  ls -l $SRC 2>/dev/null || continue
  grep -n -A25 -B3 "ISD::SELECT\|CSEL" $SRC | head -100
done

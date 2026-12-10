#!/bin/bash
for d in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RM; do
  echo ===$d===
  ls $d 2>/dev/null | head -40
done

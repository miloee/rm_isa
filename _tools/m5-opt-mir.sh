#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
LL=$PWD
for p in greedy finalize-isel; do
  echo "===== after $p"
  "$BIN/llc" -mtriple=rm -O2 -print-after="$p" -o /dev/null /mnt/d/dsh_workspace/_tmp/csuite-opt/t1_arith.ll 2>&1 | sed -n '/Machine code for function main/,/End function/p' | head -18
done

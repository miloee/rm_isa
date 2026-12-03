#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/csuite
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for n in t1_arith t4_ptr; do
  echo "== $n llc (20s)"
  timeout 20 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$n.ll" -o "$D/$n.o" 2>&1 | tail -6
  echo "  rc=$?"
done
echo '== t5 fib asm (first 60 lines)'
"$BIN/llc" -mtriple=rm -O0 "$D/t5_rec.ll" -o - 2>/dev/null | head -70

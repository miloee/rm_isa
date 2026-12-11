#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
for O in O0 O1 O2; do
  echo "=== t $O:"
  $B/llc -mtriple=rm -$O $D/t.ll -o - 2>&1 | sed -n '/^t:/,/Lfunc_end/p' | grep -E "lw|fcvt|fadd"
done
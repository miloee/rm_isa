#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
sed -i 's/%i2 = add nuw nsw i32 %i, 1/%i2 = add nuw nsw i32 %i, 1\n  %v2 = fadd float %add, 0.000000e+00/' $D/fullpat.ll
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/fullpat.ll -o /dev/null >/dev/null 2>&1
  echo "fullpat $o rc=$?"
done
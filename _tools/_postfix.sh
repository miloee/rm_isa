#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
for f in v1 v1d t1 t2 t3 fma_const fma_reg; do
  [ -f "$D/$f.ll" ] || continue
  $B/llc -mtriple=rm -O2 -filetype=obj $D/$f.ll -o /dev/null >/dev/null 2>&1
  echo "$f rc=$?"
done
echo "--- kmonly:"; $B/llc -mtriple=rm -O2 -filetype=obj /tmp/kmonly.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
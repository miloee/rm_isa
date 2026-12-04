#!/bin/bash
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in dhry_pack_1 dhry_pack_2; do
  $BIN/llc -mtriple=rm -O2 RM-Compiler/build/$f.ll -o /tmp/$f.rm.s
  $BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 RM-Compiler/build/$f.ll -o /tmp/$f.rv.s
done
cat /tmp/dhry_pack_1.rm.s /tmp/dhry_pack_2.rm.s > /tmp/all.rm.s
cat /tmp/dhry_pack_1.rv.s /tmp/dhry_pack_2.rv.s > /tmp/all.rv.s
echo '=== RM Proc_1'; sed -n '/^Proc_1:/,/Lfunc_end/p' /tmp/all.rm.s | head -70

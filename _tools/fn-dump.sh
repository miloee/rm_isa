#!/bin/bash
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
F=$1; FN=$2
$BIN/llc -mtriple=rm -O2 RM-Compiler/build-coremark/$F.ll -o /tmp/x.rm.s
$BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 RM-Compiler/build-coremark/$F.ll -o /tmp/x.rv.s
echo '=== RM'; sed -n "/^$FN:/,/Lfunc_end/p" /tmp/x.rm.s
echo '=== RV'; sed -n "/^$FN:/,/Lfunc_end/p" /tmp/x.rv.s

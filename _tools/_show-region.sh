#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=asm RM-Compiler/build-linpack/linpack.ll -o /tmp/lp.rm.s
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=asm RM-Compiler/build-linpack/linpack.ll -o /tmp/lp.rv.s
echo "=== RM main lines 120-160"
awk '/^main:/{f=1} f' /tmp/lp.rm.s | sed -n '120,160p'
echo "=== RV main lines 100-140"
awk '/^main:/{f=1} f' /tmp/lp.rv.s | sed -n '100,140p'

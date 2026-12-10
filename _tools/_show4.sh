#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=asm RM-Compiler/build-linpack/linpack.ll -o /tmp/lp.rv.s
awk '/^main:/{f=1} f' /tmp/lp.rv.s | awk '/^\.Lfunc_end/{exit} {print}' > /tmp/lp.main.rv.s
grep -n "fmadd" /tmp/lp.main.rv.s | head -3
sed -n '150,200p' /tmp/lp.main.rv.s

#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=asm RM-Compiler/build-linpack/linpack.ll -o /tmp/lp.rm.s
awk '/^main:/{f=1} f' /tmp/lp.rm.s | awk '/^\.Lfunc_end/{exit} {print}' > /tmp/lp.main.s
sed -n '175,235p' /tmp/lp.main.s

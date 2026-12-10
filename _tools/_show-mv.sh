#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=asm RM-Compiler/build-linpack/linpack.ll -o /tmp/lpmain.s
awk '/^main:/{f=1} f' /tmp/lpmain.s | awk '/^\.Lfunc_end/{exit} {print}' > /tmp/lpmain.fn.s
grep -n "mv" /tmp/lpmain.fn.s | head -40

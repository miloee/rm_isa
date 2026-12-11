#!/bin/bash
cd /mnt/d/dsh_workspace
# 先确认 i1 载入生成的代码正确（lbu 而不是空）
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
echo "=== m1 asm (i1 load + select):"
$B/llc -mtriple=rm -O1 $D/m1.ll -o - 2>&1 | tail -12
echo "=== q1 asm (i1 load + zext):"
$B/llc -mtriple=rm -O1 $D/q1.ll -o - 2>&1 | tail -10
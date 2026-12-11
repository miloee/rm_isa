#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
echo "=== q1 asm:"
$B/llc -mtriple=rm -O1 $D/q1.ll -o - 2>&1 | head -20
echo "=== m1 asm:"
$B/llc -mtriple=rm -O1 $D/m1.ll -o - 2>&1 | head -20
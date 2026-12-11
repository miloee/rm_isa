#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
echo "=== fpext(load f32) 循环:"; $B/llc -mtriple=rm -O2 $D/t.ll -o - 2>&1 | grep -E "lw|fcvt|fadd"
echo "=== trunc store:"; $B/llc -mtriple=rm -O2 $D/ts.ll -o - 2>&1 | grep -E "sw|fcvt"
echo "=== 单独 fpext/fptrunc:"
$B/llc -mtriple=rm -O2 $D/p.ll -o - 2>&1 | grep fcvt
$B/llc -mtriple=rm -O2 $D/q.ll -o - 2>&1 | grep fcvt
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
echo "=== RM (load f32 + fpext):"
$B/llc -mtriple=rm -O2 $D/h.ll -o - 2>&1 | grep -E "lw|fcvt"
echo "=== RV64 同样 IR:"
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 $D/h.ll -o - 2>&1 | grep -E "flw|fcvt|fld"
echo "=== RV64 (t.ll 循环):"
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 $D/t.ll -o - 2>&1 | grep -E "flw|fcvt|fadd"
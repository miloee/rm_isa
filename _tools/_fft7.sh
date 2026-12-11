#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/scimark2-llc
grep -c "llvm.fmuladd" $D/FFT.ll
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== RM 里 fmadd 数:"; $B/llc -mtriple=rm -O2 $D/FFT.ll -o - 2>/dev/null | grep -cE "fmadd|fmsub"
echo "=== FFT.c 里的表达式:"
grep -n "sin\|cos\|sqrt" benchmarks/scimark2/src/c/FFT.c | head
echo "=== rm_math.c cos:"
grep -n "cos" -A6 benchmarks/scimark2/port_rm/rm_math.c | head -12
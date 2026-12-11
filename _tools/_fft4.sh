#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/scimark2-llc
echo "=== FFT.ll 里的 fmuladd:"
grep -c "llvm.fmuladd" $D/FFT.ll 2>/dev/null
grep -c "llvm.fmuladd" $D/array.ll $D/math.ll 2>/dev/null
echo "=== 重编译 FFT.ll 看 fmadd 指令:"
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 $D/FFT.ll -o - 2>/dev/null | grep -cE "fmadd|fmsub"
echo "=== RV64 后端:"
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 $D/FFT.ll -o - 2>/dev/null | grep -cE "fmadd|fmsub"
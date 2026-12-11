#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/scimark2-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== FFT.o 里还有没有 fmadd:"
$B/llvm-objdump -d --triple=rm $D/FFT.o 2>/dev/null | grep -cE "fmadd|fmsub"
echo "=== sin 桩（math.o）里的 fma:"
$B/llvm-objdump -d --triple=rm $D/math.o 2>/dev/null | grep -cE "fmadd|fmsub"
echo "=== 重跑确认结果:"
bash _tools/m5-scimark2-llc.sh 2>&1 | grep -E "fft|RESULT"
#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
echo "=== matrix1_return 调用点:"
grep -n "call.*matrix1_return" $D/matrix1-matrix1.ll | head -5
echo "(空 = 没被调用)"
echo "=== kmain 是否被 clang 变成 noreturn 死循环（UB 优化）:"
sed -n '243,250p' $D/matrix1-matrix1.ll
echo "=== 对照：RV64 后端用同一份 IR 也编译进去同一个死循环:"
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-objdump -d $D/matrix1-matrix1.rv.o 2>/dev/null | tail -8
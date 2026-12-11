#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
$B/llc -mtriple=rm -O2 -stop-before=prologepilog -print-after=finalize-isel $D/fb-O2.ll -o - 2>/dev/null | head -5
echo "=== 尝试 -print-after=stack-protector / 或直接看 prologue 计算:"
# 关键：filterbank_main 里 sp 减了多少？栈上 4 个 float[256] = 4096 字节
$B/llc -mtriple=rm -O2 $D/fb-O2.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' | head -12
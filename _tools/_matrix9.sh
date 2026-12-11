#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
# 反汇编 matrix1 内核对象，看循环
$B/llvm-objdump -d --triple=rm $D/matrix1-matrix1.o 2>/dev/null | head -40
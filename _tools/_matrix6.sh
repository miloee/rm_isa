#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
# 用 RV64GC 后端编译同样的 IR，跑标准 spike 的 rv64 版本
$B/llc -mtriple=riscv64-unknown-elf -mattr=+m,+a,+f,+d,+c -filetype=obj $D/matrix1-matrix1.ll -o $D/matrix1-matrix1.rv.o 2>&1 | head -3
$B/llc -mtriple=riscv64-unknown-elf -mattr=+m,+a,+f,+d,+c -filetype=obj $D/matrix1-runner.ll -o $D/matrix1-runner.rv.o 2>&1 | head -3
ls -l $D/matrix1-*.rv.o
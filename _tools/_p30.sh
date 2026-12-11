#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/lp-dyn3
# 用新 llc 重建 RM 侧
$B/llc -mtriple=rm -O2 -filetype=obj RM-Compiler/build-linpack/linpack.ll -o $D/lp.rm.o 2>&1|head -2
$B/ld.lld -m elf64rm -e _start -o $D/linpack.rm.elf $D/start.rm.o $D/rt.rm.o $D/lp.rm.o 2>&1|head -3
bash _tools/linpack-dyn-fixed.sh 2>&1 | tail -4
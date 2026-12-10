#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
L=/mnt/d/dsh_workspace/_tmp/cmpbench/select_test.ll
$BIN/llc -mtriple=rm -O2 -filetype=obj $L -o /tmp/sel.rm.o || exit 1
$BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 -filetype=obj $L -o /tmp/sel.rv.o || exit 1
echo ---RM---
$BIN/llvm-objdump -d /tmp/sel.rm.o 2>&1 | tail -25
echo ---RV---
$BIN/llvm-objdump -d /tmp/sel.rv.o 2>&1 | tail -25

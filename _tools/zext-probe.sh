#!/bin/bash
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$BIN/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_util.ll -o _tmp/cu.s
grep -n -B3 -A2 'slli [a-z0-9]*, [a-z0-9]*, 32' _tmp/cu.s | head -40

#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
"$CLANG" -O2 -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/_tmp/atomic/a.c -o /tmp/a.ll
"$BIN/llc" -mtriple=rm -O2 -stop-after=atomic-expand /tmp/a.ll -o /tmp/a_exp.ll 2>&1 | head -3
grep -nE 'atomic|__atomic' /tmp/a_exp.ll | head -20

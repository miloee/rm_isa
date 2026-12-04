#!/bin/bash
cd /mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$CLANG -O2 -fno-builtin -S -emit-llvm _tmp/i32.c -o _tmp/i32.ll || exit 1
$BIN/llc -mtriple=rm -O2 _tmp/i32.ll -o _tmp/i32.s || exit 1
cat _tmp/i32.s

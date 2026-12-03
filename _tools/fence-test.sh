#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
"$CLANG" -O2 -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/_tmp/atomic/fence.c -o /tmp/f.ll
"$BIN/llc" -mtriple=rm -O2 -filetype=obj /tmp/f.ll -o /tmp/f.o 2>&1 | head -4
echo rc=$?
"$BIN/llc" -mtriple=rm -O2 /tmp/f.ll -o /tmp/f.s 2>/dev/null && grep -nE 'fence' /tmp/f.s | head

#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
"$CLANG" -O2 -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/RM-Compiler/tests/m6/atomictool.c -o /tmp/at3.ll
"$BIN/llc" -mtriple=rm -O2 /tmp/at3.ll -o /tmp/at3.s
grep -oE 'amo[a-z]+\.[wd]' /tmp/at3.s | sort | uniq -c

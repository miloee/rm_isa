#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/csuite
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$CLANG" -O0 -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/RM-Compiler/tests/c/t8_select.c -o "$D/t8.ll"
echo '== t8 O0 llc:'; "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/t8.ll" -o /tmp/t8.o 2>&1 | grep -m2 -E 'cannot select|LLVM ERROR' | head -3
echo '== varargs O2:'; "$BIN/llc" -mtriple=rm -O2 -filetype=obj /mnt/d/dsh_workspace/_tmp/m6varargs-opt/libc.ll -o /tmp/libc2.o 2>&1 | grep -m2 -E 'cannot select|LLVM ERROR' | head -3

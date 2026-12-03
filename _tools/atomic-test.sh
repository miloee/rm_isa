#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/atomic
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$D/a.c" -o "$D/a.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/a.ll" -o "$D/a.o" > /tmp/at.out 2>/tmp/at.err; echo rc=$?
grep -m3 -E 'cannot select|LLVM ERROR' /tmp/at.err | head -3

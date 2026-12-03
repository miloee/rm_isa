#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6c
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in v1 v2 v3 v4; do
  "$CLANG" -O0 -fno-builtin -S -emit-llvm "$D/$f.c" -o "$D/$f.ll"
  printf '%s: ' "$f"
  if timeout 30 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" 2>/dev/null; then echo OK; else echo CRASH; fi
done

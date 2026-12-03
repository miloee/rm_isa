#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6c2
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in p1 p2 p3 p4; do
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$D/$f.c" -o "$D/$f.ll"
  printf '%s: ' "$f"
  if timeout 20 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" 2>"$D/$f.err"; then echo OK; else echo "FAIL: $(grep -m1 -oE 'cannot select[^\n]*|LLVM ERROR' "$D/$f.err")"; fi
done

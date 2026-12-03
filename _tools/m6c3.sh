#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6c3
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in s1 s2 s3 s4; do
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$D/$f.c" -o "$D/$f.ll"
  printf '%s: ' "$f"
  timeout 20 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" 2>"$D/$f.err"; rc=$?
  if [ "$rc" = 0 ]; then echo OK; elif [ "$rc" = 124 ]; then echo HANG; else echo "ERR $(grep -m1 -oE 'cannot select[^\n]*' "$D/$f.err")"; fi
done

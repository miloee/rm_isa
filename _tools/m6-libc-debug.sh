#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6b
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p "$D"
for f in libc hello2; do
  echo "== clang $f"; timeout 60 "$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" && echo ok || echo FAIL
  echo "== llc $f"; timeout 60 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" 2>&1 | tail -4; echo "  rc=$?"
done

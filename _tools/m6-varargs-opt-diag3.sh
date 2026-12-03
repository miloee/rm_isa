#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6varargs-opt
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in libc varargs; do
  echo "== $f"; "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o /dev/null 2>&1 | grep -m2 -E 'cannot select|LLVM ERROR' | head -3
done

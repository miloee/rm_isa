#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/random-diff
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/rand033.O0.ll" -o /tmp/r33.o 2>/tmp/r33.err; echo rc=$?
grep -m3 -E 'unsupported|LLVM ERROR' /tmp/r33.err

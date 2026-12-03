#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/linpack-llc
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o /dev/null 2>&1 | grep -m3 -E 'cannot select|LLVM ERROR|Running pass|function @' | head -5

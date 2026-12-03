#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/random-diff
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
echo '== O0 llc'; "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/rand033.O0.ll" -o /dev/null 2>&1 | grep -m3 -E 'cannot select|LLVM ERROR' | head -4
echo '== O2 llc'; "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rand033.O2.ll" -o /dev/null 2>&1 | grep -m3 -E 'cannot select|LLVM ERROR' | head -4

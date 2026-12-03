#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6varargs-opt
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
echo '== libc'; "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/libc.ll" -o /dev/null 2>&1 | grep -E 'Running pass|function @|cannot select|LLVM ERROR' | head -5
echo '== varargs'; "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/varargs.ll" -o /dev/null 2>&1 | grep -E 'Running pass|function @|cannot select|LLVM ERROR' | head -5

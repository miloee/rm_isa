#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6varargs-opt
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
echo '== libc'; timeout 60 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/libc.ll" -o "$D/libc.o" 2>&1 | tail -4; echo "rc=$?"
echo '== varargs'; timeout 60 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/varargs.ll" -o "$D/varargs.o" 2>&1 | tail -4; echo "rc=$?"

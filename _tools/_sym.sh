#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SYM=/home/milo/rvv-alt/llvm-project/build/bin/llvm-symbolizer
ls -l $SYM 2>/dev/null || echo "no symbolizer"
LLVM_SYMBOLIZER_PATH=$SYM $B/llc -mtriple=rm -O1 -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /dev/null 2>&1 | grep -A12 "Stack dump without" | head -16
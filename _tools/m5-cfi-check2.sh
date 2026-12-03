#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/cfi
echo '== asm cfi'; "$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t1_arith.ll -o - 2>/dev/null | grep -nE '\.cfi|Lfunc_begin' | head -10
echo '== asm head'; "$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t1_arith.ll -o - 2>/dev/null | head -15
echo '== readobj sections all'; "$BIN/llvm-readobj" --sections "$D/t1.o" 2>/dev/null | grep 'Name:' | head -20

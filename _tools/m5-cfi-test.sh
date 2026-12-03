#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
D=/mnt/d/dsh_workspace/_tmp/cfi
mkdir -p "$D"
"$CLANG" -O1 -funwind-tables -S -emit-llvm /mnt/d/dsh_workspace/RM-Compiler/tests/c/t5_rec.c -o "$D/t5u.ll"
"$BIN/llc" -mtriple=rm -O1 -filetype=obj "$D/t5u.ll" -o "$D/t5u.o" 2>&1 | head -3
echo '== sections'; "$BIN/llvm-readobj" --sections "$D/t5u.o" 2>/dev/null | grep -E 'Name: \.(eh_frame|rela\.eh_frame)' | head
echo '== unwind'; "$BIN/llvm-readobj" --unwind "$D/t5u.o" 2>&1 | head -20

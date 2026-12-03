#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/cfi
mkdir -p "$D"
"$BIN/llc" -mtriple=rm -O1 -filetype=obj /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o "$D/fib.o" 2>&1 | head -3
echo '== sections'; "$BIN/llvm-readobj" --sections "$D/fib.o" 2>/dev/null | grep -E 'Name: \.(eh_frame|debug_frame|rela\.eh_frame)' | head
echo '== unwind'; "$BIN/llvm-readobj" --unwind "$D/fib.o" 2>&1 | head -20
echo '== dwarfdump frame'; "$BIN/llvm-dwarfdump" --debug-frame "$D/fib.o" 2>&1 | head -25

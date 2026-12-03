#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/cfi
echo '== fib asm cfi'; "$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o - 2>/dev/null | sed -n '/fib:/,/Lfunc_end/p' | grep -nE '\.cfi|addi r18|sd r16|ld r16' | head -12
echo '== obj sections'; "$BIN/llc" -mtriple=rm -O1 -filetype=obj /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o "$D/fib.o" 2>&1 | head -3; "$BIN/llvm-readobj" --sections "$D/fib.o" 2>/dev/null | grep 'Name:' | head -12
echo '== MCAsmInfo source'; grep -n 'ExceptionsType' /mnt/d/dsh_workspace/llvm-target/RM-mc/MCTargetDesc/RMMCAsmInfo.cpp

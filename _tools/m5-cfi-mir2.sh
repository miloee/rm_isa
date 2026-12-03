#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 -print-after=prologepilog -o /dev/null /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll 2>&1 | grep -nE 'CFI_INSTRUCTION|cfi_' | head -10
echo '--- final asm cfi count'; "$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o - 2>/dev/null | grep -c '\.cfi'

#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 -stop-after=prologepilog -o /tmp/fib.mir /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll 2>&1 | head -3
grep -nE 'CFI|cfi|ADDI.*r18' /tmp/fib.mir | head -14

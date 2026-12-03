#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 -print-after=prologepilog -o /dev/null /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll 2>&1 | sed -n '/Machine code for function fib/,/End function/p' | grep -nE 'CFI|ADDI .*r18|SD ' | head -12

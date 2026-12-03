#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 -print-after-all -o /dev/null /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll 2>&1 | grep -nE 'CFI_INSTRUCTION' | head -8

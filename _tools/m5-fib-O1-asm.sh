#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_O1.ll -o - 2>/dev/null | sed -n '/^fib:/,/Lfunc_end/p' | head -40

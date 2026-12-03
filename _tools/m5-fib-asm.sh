#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O2 /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o - 2>/dev/null | sed -n '/fib:/,/Lfunc_end/p' | sed -n '20,80p'

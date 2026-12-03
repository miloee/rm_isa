#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o /tmp/fib.s 2>&1 | head -2
echo "cfi lines: $(grep -c cfi /tmp/fib.s)"
grep -n 'cfi' /tmp/fib.s | head -8
echo '--- sections in s?'; sed -n '/fib:/,/Lfunc_end/p' /tmp/fib.s | head -12

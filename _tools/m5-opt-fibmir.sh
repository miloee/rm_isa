#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O2 -stop-after=finalize-isel /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o - 2>/dev/null | sed -n '/name:.*fib/,/^---/p' | head -45

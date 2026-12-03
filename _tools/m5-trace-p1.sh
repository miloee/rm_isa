#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 "$BIN/llc" -mtriple=rm -O2 -filetype=obj /mnt/d/dsh_workspace/_tmp/m6c2/p1.ll -o /dev/null 2>&1 | grep 'SELECT' | tail -8

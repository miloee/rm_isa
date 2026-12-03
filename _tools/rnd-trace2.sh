#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/random-diff
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/rand033.O0.ll" -o /dev/null >/tmp/x.out 2>/tmp/x.err
tail -20 /tmp/x.err

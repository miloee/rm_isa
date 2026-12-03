#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/random-diff
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/rand033.O0.ll" -o /dev/null > /tmp/rd.out 2>/tmp/rd.err; echo rc=$?
head -6 /tmp/rd.err; echo '--- tail'; tail -8 /tmp/rd.err

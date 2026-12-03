#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O2 -filetype=obj /tmp/a.ll -o /tmp/a.o > /tmp/ae.out 2>/tmp/ae.err
echo rc=$?
head -12 /tmp/ae.err

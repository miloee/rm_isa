#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$BIN/llc -mtriple=rm -O2 -filetype=obj /mnt/d/dsh_workspace/_tmp/f32sel.ll -o /tmp/f32sel.o > /mnt/d/dsh_workspace/_tmp/f32sel.log 2>&1
echo rc=$?
head -3 /mnt/d/dsh_workspace/_tmp/f32sel.log
$BIN/llvm-objdump -d /tmp/f32sel.o 2>/dev/null | tail -15

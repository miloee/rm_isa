#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=obj /tmp/kmonly.ll -o /dev/null 2>&1 | head -4 > /tmp/e2.txt
cat /tmp/e2.txt
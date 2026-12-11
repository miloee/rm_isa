#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/lmsbis/kmain.ll -o /dev/null 2>&1 | head -6 > /tmp/e.txt
cat /tmp/e.txt
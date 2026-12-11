#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O2 -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null 2>&1 > _tmp/km.trace
echo "trace lines=$(wc -l < _tmp/km.trace)"
tail -8 _tmp/km.trace
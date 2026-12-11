#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
$B/llc -mtriple=rm -O2 -stop-before=prologepilog $D/fb-O2.ll -o _tmp/fb-pre.mir 2>/dev/null
echo "rc=$?"
grep -nE "stack:|stackSize|Object|frameSize|fixedStack|frameInfo" -A6 _tmp/fb-pre.mir | head -40
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
$B/llc -mtriple=rm -O2 -stop-before=prologepilog $D/fb-O2.ll -o _tmp/fb-pre.mir 2>&1 | head -5
echo "---"
grep -nE "^stack:|^  - { id: -1|stackSize|isFrameAddressTaken" _tmp/fb-pre.mir | head -10
echo "=== filterbank_main 的 frame:"
grep -n "stackSize\|frameInfo" -A10 _tmp/fb-pre.mir | head -30
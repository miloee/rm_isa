#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
$B/llc -mtriple=rm -O1 -stop-after=peephole-opt $D/c5.ll -o _tmp/c5.mir 2>/dev/null
echo "rc=$?"
grep -nE "i1|COPY|PHI" _tmp/c5.mir 2>/dev/null | head -25
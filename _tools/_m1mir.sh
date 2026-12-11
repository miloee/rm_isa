#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
$B/llc -mtriple=rm -O1 -stop-before=peephole-opt $D/m1.ll -o _tmp/m1.mir 2>/dev/null
cat _tmp/m1.mir | sed -n '/---/,$p' | head -40
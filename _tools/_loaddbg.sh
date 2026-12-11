#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
echo "=== m1 (i1 load):"
RM_LOAD_DEBUG=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/m1.ll -o /dev/null 2>&1 | grep "LOAD " | head -4
echo "=== q1 (i1 load ptr):"
RM_LOAD_DEBUG=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/q1.ll -o /dev/null 2>&1 | grep "LOAD " | head -4
echo "=== c5 (crash):"
RM_LOAD_DEBUG=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/c5.ll -o /dev/null 2>&1 | grep "LOAD " | head -4
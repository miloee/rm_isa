#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
echo "=== c5 (crash):"
RM_CSEL_DEBUG=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/c5.ll -o /dev/null 2>&1 | grep -E "CSEL:" | tail -4
echo "=== c7 (ok):"
RM_CSEL_DEBUG=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/c7.ll -o /dev/null 2>&1 | grep -E "CSEL:" | tail -4
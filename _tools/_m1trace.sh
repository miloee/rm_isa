#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/m1.ll -o /dev/null 2>&1 | grep SELECT | head -30
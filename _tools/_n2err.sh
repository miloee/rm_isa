#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
$B/llc -mtriple=rm -O1 -filetype=obj $D/n2.ll -o /dev/null 2>&1 | head -6
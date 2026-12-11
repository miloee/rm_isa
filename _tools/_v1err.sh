#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin
$B/llc -mtriple=rm -O1 -filetype=obj $D/v1.ll -o /tmp/v1.o 2>&1 | head -8
echo "rc=$?"
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin
$B/llc -mtriple=rm -O2 -filetype=obj $D/t2.ll -o $D/x.o 2>&1 | head -5
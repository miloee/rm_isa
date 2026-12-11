#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O1 -filetype=obj /tmp/sqrtmin/t4.ll -o /tmp/x.o 2>&1 | head -4
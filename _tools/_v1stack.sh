#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin
$B/llc -mtriple=rm -O1 -filetype=obj $D/v1.ll -o /dev/null 2>&1 | sed -n '/Stack dump without/,/^$/p' | head -20
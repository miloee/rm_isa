#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/sqrtmin/fullpat.ll -o /dev/null 2>&1 | head -4
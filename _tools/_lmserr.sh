#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/malardalen-llc/lms-lms.ll -o /dev/null 2>&1 | grep -E "Running pass|error" | head -4
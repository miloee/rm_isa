#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O2 -filetype=obj _tmp/malardalen-llc/lms-lms.ll -o /dev/null 2>&1 | grep -vE "name=(EntryToken|Register|BasicBlock)" | tail -14
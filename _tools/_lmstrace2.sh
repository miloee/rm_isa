#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
F=/tmp/lms_lms.ll
ls -l $F
$B/llc -mtriple=rm -O2 -filetype=obj $F -o /dev/null >/dev/null 2>&1; echo "without-lms rc=$?"
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O2 -filetype=obj $F -o /dev/null 2>&1 | grep -vE "name=(EntryToken|Register|BasicBlock)" | tail -12
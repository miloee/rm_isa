#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
RM_ISEL_TRACE=1 timeout 90 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/lms-lms.ll -o /tmp/lms-trace.o >$D/lms-trace.log 2>&1
echo rc=$?
echo ===LAST_SELECT===
grep SELECT $D/lms-trace.log | tail -20
echo ===STACK_FUNC===
grep "Running pass" $D/lms-trace.log | head -3

#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
timeout 90 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/lms-lms.ll -o /tmp/lms-dbg.o >$D/lms-select.log 2>&1
echo rc=$?
echo ===last-select-lines===
grep "RM_SELECT" $D/lms-select.log | tail -20

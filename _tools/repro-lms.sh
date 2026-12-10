#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
OUT=/mnt/d/dsh_workspace/_tmp/lms-crash.log
timeout 90 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/lms-lms.ll -o /tmp/lms-test.o >$OUT 2>&1
echo rc=$?
wc -l $OUT

#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
OUT=/mnt/d/dsh_workspace/_tmp/lms-isel-debug.log
timeout 90 $BIN/llc -mtriple=rm -O2 -debug-only=isel -filetype=obj $D/lms-lms.ll -o /tmp/lms-dbg.o >$OUT 2>&1
echo rc=$?
wc -l $OUT
echo ===TAIL===
tail -40 $OUT

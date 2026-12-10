#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
python3 /mnt/d/dsh_workspace/_tools/extract-ir-fn.py $D/lms-lms.ll lms $D/lms-only.ll
echo ===compile lms-only===
timeout 60 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/lms-only.ll -o /tmp/lms-only.o >$D/lms-only.log 2>&1
echo rc=$?
head -8 $D/lms-only.log
echo ===compile full again===
timeout 60 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/lms-lms.ll -o /tmp/lms-full.o >$D/lms-full.log 2>&1
echo rc=$?
head -8 $D/lms-full.log

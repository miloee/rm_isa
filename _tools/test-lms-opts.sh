#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
for opt in -O0 -O1 -O2; do
  echo ===$opt===
  timeout 60 $BIN/llc -mtriple=rm $opt -filetype=obj $D/lms-lms.ll -o /tmp/lms$opt.o >$D/lms$opt.log 2>&1
  echo rc=$?
  head -2 $D/lms$opt.log
done

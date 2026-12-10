#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
timeout 60 $BIN/llc -mtriple=rm -O2 -verify-machineinstrs -filetype=obj $D/lms-lms.ll -o /tmp/lms-verify.o >$D/lms-verify.log 2>&1
echo rc=$?
head -20 $D/lms-verify.log

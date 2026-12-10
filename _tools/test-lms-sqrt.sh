#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
for k in lms sqrt; do
  echo ===$k===
  timeout 90 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/$k-$k.ll -o /tmp/$k-test.o >/tmp/$k-test.log 2>&1
  echo rc=$?
  tail -5 /tmp/$k-test.log
done

#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
for opt in '+f' '+f,+d' '-f,-d'; do
  echo "--- mattr=$opt"
  $B/llc -mtriple=rm -O2 -mattr=$opt -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /tmp/s.o >/dev/null 2>&1
  echo rc=$?
done
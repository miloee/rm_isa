#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O1 -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /tmp/s.o > /tmp/sqrt-trace.log 2>&1
echo "rc=$?"
tail -30 /tmp/sqrt-trace.log
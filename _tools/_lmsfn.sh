#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 逐函数编译，找出崩溃函数
for fn in $(grep -oE "^define [^@]*@[a-zA-Z0-9_.]+" _tmp/malardalen-llc/lms-lms.ll | sed 's/.*@//' | head -20); do
  :
done
grep -E "^define" _tmp/malardalen-llc/lms-lms.ll | head -12
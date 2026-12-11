#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SRC=_tmp/malardalen-llc/lms-lms.ll
D=_tmp/lmsbis; rm -rf $D; mkdir -p $D
# 只保留一个函数 + 声明
extract(){ awk -v fn="$1" '
  /^declare/ {print; next}
  $0 ~ "^define.*@"fn"\(" {inf=1}
  inf {print}
  inf && /^}/ {inf=0}
' $SRC > "$D/$1.ll"; }
extract lms
extract kmain
extract lms_rand
for f in lms kmain lms_rand; do
  $B/llc -mtriple=rm -O2 -filetype=obj $D/$f.ll -o /dev/null >/dev/null 2>&1
  echo "$f rc=$?"
done
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null >/dev/null 2>&1
  echo "kmonly $o rc=$?"
done
# 关闭 machine scheduler 试试
$B/llc -mtriple=rm -O2 -enable-misched=false -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null >/dev/null 2>&1; echo "no-misched rc=$?"
$B/llc -mtriple=rm -O2 -pre-RA-sched=list-burr -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null >/dev/null 2>&1; echo "list-burr rc=$?"
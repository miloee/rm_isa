#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/sqrtmin
for f in v1 v1d; do
  for o in O0 O1 O2; do
    $B/llc -mtriple=rm -$o -filetype=obj $D/$f.ll -o /dev/null >/dev/null 2>&1
    echo "$f $o rc=$?"
  done
done
echo "--- sqrt:"
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /dev/null >/dev/null 2>&1
  echo "sqrt $o rc=$?"
done
echo "--- lms:"
for o in O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj _tmp/malardalen-llc/lms-lms.ll -o /dev/null >/dev/null 2>&1
  echo "lms $o rc=$?"
done
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O2 -filetype=obj /tmp/kmonly.ll -o /dev/null 2>&1 > /tmp/km.trace
grep -c "SELECT" /tmp/km.trace
tail -6 /tmp/km.trace
echo "=== 最后 20 条 SELECT（含被过滤的）:"
grep "SELECT" /tmp/km.trace | tail -20
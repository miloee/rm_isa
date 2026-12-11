#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O0 -filetype=obj _tmp/lmsbis/noloop2.ll -o /dev/null > /dev/null 2>_tmp/nl2.trace
echo "noloop2 (ok) trace tail:"; tail -3 _tmp/nl2.trace
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O0 -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null > /dev/null 2>_tmp/km.trace
echo "kmonly (crash) trace tail:"; tail -3 _tmp/km.trace
echo "lines: $(wc -l < _tmp/km.trace) vs $(wc -l < _tmp/nl2.trace)"
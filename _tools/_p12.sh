#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_PAIR_DEBUG=1 $B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o /dev/null 2>&1 | grep RMPairMem | head -6
echo "=== 尾声的 ld 形式:"
grep -nE "^\s+(ld|ldp) r1[0-9], |^\s+(ld|ldp) r[89], " _tmp/clj5.s | head -10
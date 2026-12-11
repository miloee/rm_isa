#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_PAIR_DEBUG=1 $B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o /dev/null 2>&1 | grep -E "RMPairMem|crash" | head -8
echo "=== 用 -verify-machineinstrs:"
$B/llc -mtriple=rm -O2 -verify-machineinstrs RM-Compiler/build-coremark/core_list_join.ll -o /dev/null 2>&1 | head -8
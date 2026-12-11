#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RM_PAIR_DEBUG=1 RM_PAIR_DEBUG_WHY=1 $B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o /dev/null 2>&1 | grep -A4 -B1 "calc_func" | head -20
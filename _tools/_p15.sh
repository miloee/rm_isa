#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 打印 calc_func 收尾部分的所有 LD/SD 行
RM_PAIR_DEBUG=1 RM_PAIR_DEBUG_WHY=1 $B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o /dev/null 2>&1 | sed -n '/calc_func/,/cmp_complex/p' | head -20
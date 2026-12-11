#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# PEI 之后 pass 顺序：加打印看 SD 的操作数
$B/llc -mtriple=rm -O2 -print-after=prologepilog RM-Compiler/build-coremark/core_list_join.ll -o /dev/null 2>/dev/null | grep -nE "^\s+(LD|SD)" | head -8
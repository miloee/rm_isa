#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 看 prologue 阶段 MIR（PEI 之后）的 SD 形式
$B/llc -mtriple=rm -O2 -stop-after=prologepilog RM-Compiler/build-coremark/core_list_join.ll -o _tmp/clj.mir 2>&1|head -3
grep -nE "^\s+(LD|SD|LDP|STP)" _tmp/clj.mir | head -12
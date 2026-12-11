#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_main.ll -o - 2>/dev/null | sed -n '/^core_bench_list:/,/Lfunc_end/p' | head -25
echo "=== 找所有相邻 ld/sd 对:"
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_main.ll -o - 2>/dev/null | grep -nE "^\s+(ld|sd) " | head -20
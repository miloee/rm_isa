#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o - 2>/dev/null > _tmp/clj2.s
echo "=== ldp/stp 数量:"; grep -cE "^\s+(ldp|stp) " _tmp/clj2.s
echo "=== 前 20 条:"; grep -nE "^\s+(ld|sd|ldp|stp) " _tmp/clj2.s | head -14
echo "=== 总指令数对比:"
echo "new: $(grep -cE '^\s+[a-z]' _tmp/clj2.s)"
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o - 2>/dev/null | wc -l
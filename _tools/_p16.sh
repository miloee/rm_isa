#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o - 2>/dev/null > _tmp/clj6.s
echo "ldp/stp: $(grep -cE '^\s+(ldp|stp) ' _tmp/clj6.s)  总指令: $(grep -cE '^\s+[a-z]' _tmp/clj6.s) (was 756)"
grep -nE "^\s+(ld|sd|ldp|stp) r" _tmp/clj6.s | head -12
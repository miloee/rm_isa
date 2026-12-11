#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o - 2>/dev/null > _tmp/clj3.s
echo "ldp/stp count: $(grep -cE '^\s+(ldp|stp) ' _tmp/clj3.s)"
echo "总指令: $(grep -cE '^\s+[a-z]' _tmp/clj3.s)  (之前 756)"
grep -nE "^\s+(ld|sd|ldp|stp) r" _tmp/clj3.s | head -12
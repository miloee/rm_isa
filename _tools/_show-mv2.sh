#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=asm RM-Compiler/build-coremark/core_list_join.ll -o /tmp/clj.s
awk '/^core_bench_list:/{f=1} f' /tmp/clj.s | awk '/^\.Lfunc_end/{exit} {print}' > /tmp/clj.fn.s
grep -n "mv" /tmp/clj.fn.s | head -30
echo "--- total lines:"; wc -l < /tmp/clj.fn.s

#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 RM-Compiler/build-coremark/core_list_join.ll -o - 2>/dev/null > _tmp/clj.s
grep -nE "^\s+(ld|sd) " _tmp/clj.s | head -40
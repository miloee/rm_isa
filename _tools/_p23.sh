#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 看 dhry_pack_1 里 mv 的上下文
$B/llc -mtriple=rm -O2 RM-Compiler/build/dhry_pack_1.ll -o - 2>/dev/null > _tmp/dh.s
echo "mv 数: $(grep -cE '^\s+mv ' _tmp/dh.s) / 总 $(grep -cE '^\s+[a-z]' _tmp/dh.s)"
grep -nE "^\s+mv " _tmp/dh.s | head -12
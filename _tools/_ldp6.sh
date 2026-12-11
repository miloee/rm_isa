#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# callee-saved 保存/恢复模式的分布：offsets 递减 vs 递增
grep -nE "^\s+(ld|sd) r[0-9]+, [0-9]+\(r18\)" _tmp/clj.s | head -20
echo "=== 统计所有模块里 callee-saved 对:"
for m in RM-Compiler/build-coremark/*.ll RM-Compiler/build/*.ll RM-Compiler/build-linpack/*.ll; do
  n=$($B/llc -mtriple=rm -O2 $m -o - 2>/dev/null | grep -cE "^\s+(ld|sd) r[0-9]+, [0-9]+\(r18\)")
  echo "$(basename $m): $n"
done
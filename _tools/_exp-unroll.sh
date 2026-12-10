#!/bin/bash
# 实验：不同 unroll 阈值下 Dhrystone 的静态规模与动态分支数
set -uo pipefail
cd /mnt/d/dsh_workspace
D=_tmp/cmpbench
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RMSIM=RM-Tools/sim/rmsim
ls "$D/rt.rm.o" "$D/start.rm.o" >/dev/null 2>&1 || bash _tools/build-cmp-bench.sh >/dev/null 2>&1
for th in 0 150 300 600 1200; do
  $B/llc -unroll-threshold=$th -mtriple=rm -O2 -filetype=obj RM-Compiler/build/dhry_pack_1.ll -o "$D/x1.o" || continue
  $B/llc -unroll-threshold=$th -mtriple=rm -O2 -filetype=obj RM-Compiler/build/dhry_pack_2.ll -o "$D/x2.o" || continue
  $B/ld.lld -m elf64rm -e _start -o "$D/x.elf" "$D/start.rm.o" "$D/rt.rm.o" "$D/x1.o" "$D/x2.o" || { echo "link fail $th"; continue; }
  sz=$($B/llvm-objdump -d --no-show-raw-insn "$D/x.elf" | grep -cE "^\s+[0-9a-f]+:")
  st=$($RMSIM --elf "$D/x.elf" --stats 2>&1 >/dev/null | grep -o "steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*" | head -1)
  echo "unroll=$th  static=$sz  $st"
done
echo "--- 基线（当前编译器，不传 unroll 参数）"
$B/llc -mtriple=rm -O2 -filetype=obj RM-Compiler/build/dhry_pack_1.ll -o "$D/y1.o"
$B/llc -mtriple=rm -O2 -filetype=obj RM-Compiler/build/dhry_pack_2.ll -o "$D/y2.o"
$B/ld.lld -m elf64rm -e _start -o "$D/y.elf" "$D/start.rm.o" "$D/rt.rm.o" "$D/y1.o" "$D/y2.o"
sz=$($B/llvm-objdump -d --no-show-raw-insn "$D/y.elf" | grep -cE "^\s+[0-9a-f]+:")
st=$($RMSIM --elf "$D/y.elf" --stats 2>&1 >/dev/null | grep -o "steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*" | head -1)
echo "baseline     static=$sz  $st"
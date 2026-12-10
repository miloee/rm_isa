#!/bin/bash
# 通用动态指令对比：对 _tmp/cmp-bench/<name>.{rm,rv}.elf 取 RM(rmsim --stats) 与 RV(spike --log-commits) 计数。
# RV 侧与 RM 侧由同一 clang IR、同一 LLVM llc/lld、-O2、no-op runtime 构建，排除编译器差异。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cmp-bench
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p "$D/log"
printf "%-18s %10s %10s %8s | %10s %10s %8s | %s\n" BENCH RM_steps RM_condbr RM_jumps RV_insn RV_condbr RV_jumps RV_B/R
for elf in "$D"/*.rm.elf; do
  name=$(basename "$elf" .rm.elf)
  rv="$D/$name.rv.elf"
  [ -f "$rv" ] || continue
  timeout 120 "$RMSIM" --elf "$elf" --stats >/dev/null 2>"$D/log/$name.rm.stat"
  st=$(grep -o "steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*" "$D/log/$name.rm.stat" | head -1)
  rms=$(echo "$st" | sed -E "s/.*steps=([0-9]+).*condbr=([0-9]+).*jumps=([0-9]+).*/\1 \2 \3/")
  set -- $rms; rs=$1; rc=$2; rj=$3
  tohost=$($BIN/llvm-readobj --symbols "$rv" 2>/dev/null | awk '/Symbol \{/{s=1} s&&/Name: tohost/{n=1} s&&n&&/Value:/{print $2; exit}')
  timeout 300 "$SPIKE" --isa=rv64gc --log-commits --log="$D/log/$name.rv.log" "$rv" >/dev/null 2>"$D/log/$name.rv.err"
  rvc=$($BIN/llvm-readobj --symbols "$rv" 2>/dev/null | awk '/Symbol \{/{s=1} s&&/Name: tohost/{n=1} s&&n&&/Value:/{print $2; exit}')
  rvs=$(python3 "$ROOT/_tools/rv-log-count.py" "--tohost=$rvc" "$D/log/$name.rv.log")
  vis=$(echo "$rvs" | sed -E "s/.*instructions=([0-9]+) condbr=([0-9]+) jumps=([0-9]+).*/\1 \2 \3/")
  set -- $vis; vi=$1; vc=$2; vj=$3
  printf "%-18s %10s %10s %8s | %10s %10s %8s | %s\n" "$name" "$rs" "$rc" "$rj" "$vi" "$vc" "$vj" "$(python3 -c "print(f\"{int('$vi')/int('$rs'):.3f}x\")")"
done

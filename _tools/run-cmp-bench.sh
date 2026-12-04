#!/bin/bash
# 动态指令/分支对比：RM 用模拟器 --stats；RV 用上游 spike --log-commits 计数。
# 两侧：同一份 LLVM 23.1.7、同一份 clang IR、同一 -O2、同一 no-op 运行库、
# 同一个 lld；RV 计数在写 tohost 之前截止，排除停机自旋。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cmpbench
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p $ROOT/_tmp/cmpbench/log
echo '--- RM (rmsim --stats)'
for b in coremark dhrystone; do
  timeout 120 "$RMSIM" --elf "$D/$b.rm.elf" --dump-regs --stats >/dev/null 2>"$D/log/$b.rm.stat"
  echo "$b rm: $(grep -o 'steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*' "$D/log/$b.rm.stat" | head -1)"
done
echo '--- RV64GC (spike --log-commits)'
for b in coremark dhrystone; do
  tohost=$($BIN/llvm-readobj --symbols "$D/$b.rv.elf" 2>/dev/null | awk '/Symbol \{/{s=1} s&&/Name: tohost/{n=1} s&&n&&/Value:/{print $2; exit}')
  timeout 300 "$SPIKE" --isa=rv64gc --log-commits --log="$D/log/$b.rv.log" "$D/$b.rv.elf" >/dev/null 2>"$D/log/$b.rv.err"
  echo "$b rv rc=$? tohost=$tohost"
  python3 "$ROOT/_tools/rv-log-count.py" "--tohost=$tohost" "$D/log/$b.rv.log"
done

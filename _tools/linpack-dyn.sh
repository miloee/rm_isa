#!/bin/bash
# LINPACK 动态指令对比：同一份 clang IR / 同一 -O2 / 同一 runtime，RM 用 rmsim --stats，
# RV64GC 用上游 spike --log-commits（计数截止到写 tohost 之前）。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
P=$ROOT/benchmarks/linpack/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/linpack-dyn
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D/log"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
[ -f "$D/linpack.ll" ] || "$CLANG" $BASE -O2 -isystem "$STUBS" -I"$P" -o "$D/linpack.ll" "$P/linpack_rm.c" || exit 1

# RM 侧（复用验收脚本的产物，若不存在则重建）
if [ ! -f "$ROOT/_tmp/linpack-llc/linpack.elf" ]; then
  bash "$ROOT/_tools/m5-linpack-llc.sh" >/dev/null 2>&1 || exit 1
fi
rmelf=$ROOT/_tmp/linpack-llc/linpack.elf

# RV64 侧
"$CLANG" -O2 -fno-builtin -mabi=lp64d -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.rv.ll" || exit 1
"$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$D/linpack.ll" -o "$D/linpack.rv.o" || exit 1
"$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$D/rt.rv.ll" -o "$D/rt.rv.o" || exit 1
"$BIN/llvm-mc" -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj "$ROOT/_tools/rvbench/start.s" -o "$D/start.rv.o" || exit 1
"$BIN/ld.lld" -m elf64lriscv -T "$ROOT/_tools/rvbench/rv.ld" -o "$D/linpack.rv.elf" "$D/start.rv.o" "$D/rt.rv.o" "$D/linpack.rv.o" || exit 1

echo "--- RM (rmsim --stats)"
"$RMSIM" --elf "$rmelf" --syscall --stats >/dev/null 2>"$D/log/linpack.rm.stat"
grep -o "steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*" "$D/log/linpack.rm.stat" | head -1

echo "--- RV64GC (spike --log-commits)"
th=$($BIN/llvm-readobj --symbols "$D/linpack.rv.elf" 2>/dev/null | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
timeout 600 "$SPIKE" --isa=rv64gc --log-commits --log="$D/log/linpack.rv.log" "$D/linpack.rv.elf" >/dev/null 2>&1
echo "spike rc=$? tohost=$th"
python3 "$ROOT/_tools/rv-log-count.py" "--tohost=$th" "$D/log/linpack.rv.log"

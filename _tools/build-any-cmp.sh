#!/bin/bash
# 通用 RM/RV 对比构建：对给定 .ll 列表（同一 clang IR）分别 llc -O2 到 rm/riscv64，
# 用同一 no-op runtime + 各自 start.s 链接，产出 _tmp/cmp-bench/<name>.{rm,rv}.elf。
# 用法: bash _tools/build-any-cmp.sh <name> <ll1> [ll2 ...]
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cmp-bench
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
RVBIN=$BIN
mkdir -p "$D"
name=$1; shift
[ $# -ge 1 ] || { echo "usage: build-any-cmp.sh NAME LL..."; exit 2; }

# runtimes (once)
if [ ! -f "$D/rt.rm.o" ]; then
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/bench-noop-runtime.c" -o "$D/rt.ll" || exit 1
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.rm.o" || exit 1
  printf ".text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n" > "$D/start.rm.s"
  "$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.rm.s" -o "$D/start.rm.o" || exit 1
  "$CLANG" -O2 -fno-builtin -mabi=lp64d -S -emit-llvm "$ROOT/_tools/bench-noop-runtime.c" -o "$D/rt.rv.ll" || exit 1
  "$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$D/rt.rv.ll" -o "$D/rt.rv.o" || exit 1
  "$BIN/llvm-mc" -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj "$ROOT/_tools/rvbench/start.s" -o "$D/start.rv.o" || exit 1
fi

rmobjs="$D/start.rm.o $D/rt.rm.o"
rvobjs="$D/start.rv.o $D/rt.rv.o"
for ll in "$@"; do
  b=$(basename "$ll" .ll)
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$ll" -o "$D/$b.rm.o" || exit 1
  "$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$ll" -o "$D/$b.rv.o" || exit 1
  rmobjs="$rmobjs $D/$b.rm.o"
  rvobjs="$rvobjs $D/$b.rv.o"
done
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.rm.elf" $rmobjs || exit 1
"$BIN/ld.lld" -m elf64lriscv -T "$ROOT/_tools/rvbench/rv.ld" -o "$D/$name.rv.elf" $rvobjs || exit 1
echo "built $name: $D/$name.{rm,rv}.elf"

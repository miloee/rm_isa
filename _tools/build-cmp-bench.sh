#!/bin/bash
# 构建动态指令/分支对比用的 RM 与 RV64 基准（同 IR / 同 -O2 / 同 no-op runtime）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cmpbench
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
GCC=riscv64-linux-gnu-gcc
LD=riscv64-linux-gnu-ld
mkdir -p "$D"

# ---- RM 侧 ----
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/bench-noop-runtime.c" -o "$D/rt.ll" || exit 1
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.rm.o" || exit 1
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.rm.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.rm.s" -o "$D/start.rm.o" || exit 1
build_rm() {
  local name="$1"; shift
  local objs="$D/start.rm.o $D/rt.rm.o"
  for f in "$@"; do
    "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$f" -o "$D/$(basename "$f" .ll).rm.o" || return 1
    objs="$objs $D/$(basename "$f" .ll).rm.o"
  done
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.rm.elf" $objs || return 1
}

# ---- RV64 侧：与 RM 侧用同一套 LLVM（clang→llc）和同一个 lld ----
# 之前用 riscv64-linux-gnu-gcc 编译运行库、GNU ld 链接，与 RM 侧不对称，
# 混入了编译器/链接器差异，不能当纯 ISA 对比。
# 必须带 -mabi=lp64d：否则 IR 缺少 target-abi 模块标志，llc 产出的对象
# e_flags 是软浮点，和 benchmark 对象（lp64d）链接冲突。
"$CLANG" -O2 -fno-builtin -mabi=lp64d -S -emit-llvm "$ROOT/_tools/bench-noop-runtime.c" -o "$D/rt.rv.ll" || exit 1
"$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 \
    -filetype=obj "$D/rt.rv.ll" -o "$D/rt.rv.o" || exit 1
# 注意：所有 RV 侧对象都由 llc/llvm-mc 生成，e_flags 一致（软浮点 ABI 标志），
# 链接时不会冲突；实际调用约定由 llc 的默认 -target-abi 决定，两侧同源。
"$BIN/llvm-mc" -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj \
    "$ROOT/_tools/rvbench/start.s" -o "$D/start.rv.o" || exit 1
build_rv() {
  local name="$1"; shift
  local objs="$D/start.rv.o $D/rt.rv.o"
  for f in "$@"; do
    "$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$f" -o "$D/$(basename "$f" .ll).rv.o" || return 1
    objs="$objs $D/$(basename "$f" .ll).rv.o"
  done
  "$BIN/ld.lld" -m elf64lriscv -T "$ROOT/_tools/rvbench/rv.ld" -o "$D/$name.rv.elf" $objs || return 1
}

RMIR=$ROOT/RM-Compiler
CM="$RMIR/build-coremark/core_main.ll $RMIR/build-coremark/core_list_join.ll $RMIR/build-coremark/core_matrix.ll $RMIR/build-coremark/core_state.ll $RMIR/build-coremark/core_util.ll $RMIR/build-coremark/portme.ll"
DH="$RMIR/build/dhry_pack_1.ll $RMIR/build/dhry_pack_2.ll"
build_rm coremark $CM || exit 1
build_rm dhrystone $DH || exit 1
build_rv coremark $CM || exit 1
build_rv dhrystone $DH || exit 1
echo "built: $D/*.elf"

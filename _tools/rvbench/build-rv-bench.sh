#!/bin/bash
# 构建 RV64GC 基准（与 RM 同 IR、同 -O2、同运行库源码、同 no-op rm_write）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/rvbench
CC=riscv64-linux-gnu-gcc
LD=riscv64-linux-gnu-ld
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p "$D"
# 运行库（两侧同一份源码；这里用 riscv gcc -O2 编译）
$CC -O2 -mcmodel=medany -ffreestanding -fno-builtin -c "$ROOT/_tools/m5-bench-runtime.c" -o "$D/runtime.o" || exit 1
$CC -O2 -ffreestanding -fno-builtin -c "$ROOT/_tools/rvbench/rvstub.c" -o "$D/rvstub.o" || exit 1
$CC -mcmodel=medany -c "$ROOT/_tools/rvbench/start.s" -o "$D/start.o" || exit 1
build_one() {
  local name="$1"; shift
  local objs="$D/start.o $D/runtime.o $D/rvstub.o"
  for f in "$@"; do
    "$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$f" -o "$D/$(basename "$f" .ll).rv.o" || return 1
    objs="$objs $D/$(basename "$f" .ll).rv.o"
  done
  $LD -m elf64lriscv -Ttext=0x80001000 -e _start -o "$D/$name.elf" $objs || return 1
  echo "built $D/$name.elf"
}
RMIR=$ROOT/RM-Compiler
build_one coremark $RMIR/build-coremark/core_main.ll $RMIR/build-coremark/core_list_join.ll $RMIR/build-coremark/core_matrix.ll $RMIR/build-coremark/core_state.ll $RMIR/build-coremark/core_util.ll $RMIR/build-coremark/portme.ll || exit 1
build_one dhrystone $RMIR/build/dhry_pack_1.ll $RMIR/build/dhry_pack_2.ll || exit 1

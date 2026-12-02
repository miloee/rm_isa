#!/bin/bash
# Linpack -> LLVM IR（RM 编译器前端）
set -e
CL="${RM_CLANG:-clang}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-linpack"
STUBS=/mnt/d/dsh_workspace/benchmarks/stubs
P=/mnt/d/dsh_workspace/benchmarks/linpack/port_rm
mkdir -p "$OUT"
rm -f "$OUT"/*.ll
BASE="--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -fno-jump-tables -std=gnu89 -w -S -emit-llvm"
"$CL" $BASE -O${OPT:-2} -isystem "$STUBS" -I"$P" -o "$OUT/linpack.ll" "$P/linpack_rm.c"
"$CL" $BASE -O1 -fno-inline -I"$ROOT/lib" -o "$OUT/rm_libc.ll" "$ROOT/lib/rm_libc.c"
"$CL" $BASE -O2 -I"$ROOT/lib" -o "$OUT/rm_printf.ll" "$ROOT/lib/rm_printf.c"
echo "IR 编译完成: $OUT/*.ll"

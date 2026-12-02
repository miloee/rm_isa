#!/bin/bash
# 第一步（WSL）：C -> clang IR -> 合并为 merged.ll
set -e
CL=/home/milo/rvv-alt/llvm-project/build/bin/clang
ROOT=/mnt/d/dsh_workspace/RM-Compiler
OUT=$ROOT/build
mkdir -p $OUT
rm -f $OUT/*.ll
BASE="--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -w -S -emit-llvm"
for src in "$@"; do
  base=$(basename "$src" .c)
  case "$src" in
    */rm_libc.c) $CL $BASE -O1 -fno-inline -I$ROOT/lib -o $OUT/$base.ll "$src" ;;
    *)           $CL $BASE -O2 -I$ROOT/lib -o $OUT/$base.ll "$src" ;;
  esac
done
cat $OUT/*.ll > $OUT/merged.ll
echo "IR 合并完成: $OUT/merged.ll ($(wc -l < $OUT/merged.ll) 行)"

#!/bin/bash
# RM 编译器：C 源码 -> clang IR -> 合并 merged.ll（在 WSL 里跑）
# 用法: tools/build.sh <文件.c>...
# 需要 clang（可用 RM_CLANG 覆盖），默认取 PATH 里的 clang
set -e

CL="${RM_CLANG:-clang}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"          # RM-Compiler/
OUT="$ROOT/build"
STUBS="$(cd "$ROOT/.." && pwd)/benchmarks/stubs"

mkdir -p "$OUT"
rm -f "$OUT"/*.ll

BASE="--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm ${EXTRA:-}"

for src in "$@"; do
  base=$(basename "$src" .c)
  case "$src" in
    */rm_libc.c) "$CL" $BASE -O1 -fno-inline -I"$ROOT/lib" -o "$OUT/$base.ll" "$src" ;;
    *)           if [ -d "$STUBS" ]; then
                   "$CL" $BASE -O${OPT:-2} -I"$ROOT/lib" -I"$STUBS" -o "$OUT/$base.ll" "$src"
                 else
                   "$CL" $BASE -O${OPT:-2} -I"$ROOT/lib" -o "$OUT/$base.ll" "$src"
                 fi ;;
  esac
done

cat "$OUT"/*.ll > "$OUT/merged.ll"
echo "IR 合并完成: $OUT/merged.ll ($(wc -l < "$OUT/merged.ll") 行)"

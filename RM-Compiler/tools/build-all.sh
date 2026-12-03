#!/bin/bash
# 重建三基准的 LLVM IR（dhrystone / CoreMark / Linpack），供 run-*-sim.mjs 使用。
# 用法（WSL 内）：RM_CLANG=/path/to/clang bash RM-Compiler/tools/build-all.sh
# 默认 RM_CLANG=clang（需在 PATH 里）。IR 输出到 RM-Compiler/build*/。
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"          # RM-Compiler/
BENCH="$(cd "$ROOT/.." && pwd)/benchmarks"
export RM_CLANG="${RM_CLANG:-clang}"

bash "$ROOT/tools/build.sh" \
  "$BENCH/dhrystone/dhrystone-master/v2.0/dhry_pack_1.c" \
  "$BENCH/dhrystone/dhrystone-master/v2.0/dhry_pack_2.c" \
  "$ROOT/lib/rm_libc.c"

bash "$ROOT/tools/build-coremark.sh"
bash "$ROOT/tools/build-linpack.sh"
echo "三基准 IR 重建完成"

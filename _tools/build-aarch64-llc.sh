#!/bin/bash
# 在官方 LLVM 23.1.7 树上单独构建 AArch64 后端（仅 llc + llvm-objdump），
# 用于与 RM 做"同一份 IR、同一版本、同一 -O2"的指令数/分支数对比。
set -euo pipefail
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
BUILD=/home/milo/rvv-alt/llvm-official/build-aarch64
cmake -S "$SRC/llvm" -B "$BUILD" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_TARGETS_TO_BUILD=AArch64 \
  -DLLVM_ENABLE_PROJECTS= \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_LIBXML2=OFF \
  -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_BUILD_UTILS=OFF -DLLVM_BUILD_TOOLS=ON > /tmp/aarch64-cfg.log 2>&1
echo "CONFIG OK"
cmake --build "$BUILD" -j"$(nproc)" --target llc llvm-objdump > /tmp/aarch64-build.log 2>&1
echo "BUILD OK"
"$BUILD/bin/llc" --version | tail -6

#!/bin/bash
# 把 RM MC 层装进 WSL 的 LLVM 源码树，配置并编译 llvm-mc。
# 用法: bash build-rm-mc.sh [LLVM源码目录] [构建目录]
set -e
LLVM_SRC=${1:-/home/milo/rvv-alt/llvm-project}
BUILD_DIR=${2:-$LLVM_SRC/build-rm}
HERE=$(cd "$(dirname "$0")" && pwd)

echo "== 1) 备份旧 target（如存在） =="
if [ -d "$LLVM_SRC/llvm/lib/Target/RM" ]; then
  rm -rf "$LLVM_SRC/../RM-backup-$(date +%Y%m%d-%H%M%S)"
  mv "$LLVM_SRC/llvm/lib/Target/RM" "$LLVM_SRC/../RM-backup-$(date +%Y%m%d-%H%M%S)"
fi
mkdir -p "$LLVM_SRC/llvm/lib/Target/RM"
cp -r "$HERE/." "$LLVM_SRC/llvm/lib/Target/RM/"
# AsmPrinters.def 只 glob target 根目录的 *AsmPrinter.cpp，所以把 CodeGen 下的挪到根
cp "$HERE/CodeGen/RMAsmPrinter.cpp" "$LLVM_SRC/llvm/lib/Target/RM/RMAsmPrinter.cpp"
cp "$HERE/CodeGen/RMAsmPrinter.h" "$LLVM_SRC/llvm/lib/Target/RM/RMAsmPrinter.h"
rm -f "$LLVM_SRC/llvm/lib/Target/RM/CodeGen/RMAsmPrinter.cpp" "$LLVM_SRC/llvm/lib/Target/RM/CodeGen/RMAsmPrinter.h"
rm -rf "$LLVM_SRC/llvm/lib/Target/RM/patches" \
       "$LLVM_SRC/llvm/lib/Target/RM/utils/check-encodings.mjs" \
       "$LLVM_SRC/llvm/lib/Target/RM/build-rm-mc.sh" \
       "$LLVM_SRC/llvm/lib/Target/RM/README.md"

echo "== 2) 应用 Triple / DataLayout / CMakeLists 补丁（若尚未应用） =="
cd "$LLVM_SRC"
if ! grep -q 'RM (RISC-V MILO)' llvm/include/llvm/TargetParser/Triple.h; then
  git apply "$HERE/patches/llvm-rm-arch.patch"
  echo "patched"
else
  echo "already patched"
fi

echo "== 3) 配置（RM 作为实验 target，保留 RISCV） =="
cmake -S llvm -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_TARGETS_TO_BUILD=RISCV \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM \
  -DLLVM_ENABLE_PROJECTS= \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_LIBXML2=OFF \
  -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_BUILD_UTILS=OFF -DLLVM_BUILD_TOOLS=ON

echo "== 4) 编译 llvm-mc =="
cmake --build "$BUILD_DIR" -j"$(nproc)" --target llvm-mc
echo "== done: $BUILD_DIR/bin/llvm-mc =="

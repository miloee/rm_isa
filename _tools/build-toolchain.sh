#!/bin/bash
# RM 工具链完整构建：把 RM target + clang 集成安装进 LLVM 源码树并编译，
# 然后重建两个 RM 模拟器（rmsim + spike-rm）。
#
#   bash _tools/fetch-deps.sh          # 先拉 LLVM 源码（一次）
#   bash _tools/build-toolchain.sh     # 编译
#   bash _tools/smoke-test.sh          # 验证
#
# 用法: bash _tools/build-toolchain.sh [--no-sims] [--no-clang]
# 环境变量: RM_ROOT / LLVM_SRC / LLVM_BUILD / JOBS（见 _tools/rm-env.sh）
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"
cd "$RM_ROOT"

WANT_CLANG=1
WANT_SIMS=1
for a in "$@"; do
  case "$a" in
    --no-clang) WANT_CLANG=0 ;;
    --no-sims)  WANT_SIMS=0 ;;
  esac
done

rm_env_summary

if [ ! -d "$LLVM_SRC/llvm" ]; then
  echo "ERROR: 找不到 LLVM 源码树 $LLVM_SRC"
  echo "       先跑: bash _tools/fetch-deps.sh"
  exit 1
fi

t0=$(date +%s)

echo "--- 1/4 安装 RM target 源码（LLVM + lld）"
bash llvm-target/RM-mc/build-rm-lld.sh "$LLVM_SRC" "$LLVM_BUILD" --no-build \
  || { echo "BUILD FAILED (install)"; exit 1; }

if [ "$WANT_CLANG" = 1 ]; then
  echo "--- 2/4 接入 clang（TargetInfo + driver）"
  python3 llvm-target/RM-mc/M7/apply-clang-rm.py "$LLVM_SRC" \
    && python3 llvm-target/RM-mc/M7/apply-clang-rm-driver.py "$LLVM_SRC" \
    || { echo "BUILD FAILED (clang patch)"; exit 1; }
else
  echo "--- 2/4 跳过 clang 集成"
fi

echo "--- 3/4 configure + 编译工具链 (JOBS=$JOBS)"
PROJECTS="lld"
[ "$WANT_CLANG" = 1 ] && PROJECTS="lld;clang"
cmake -S "$LLVM_SRC/llvm" -B "$LLVM_BUILD" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_TARGETS_TO_BUILD=RISCV \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM \
  -DLLVM_ENABLE_PROJECTS="$PROJECTS" \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_LIBXML2=OFF \
  -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_BUILD_UTILS=OFF -DLLVM_BUILD_TOOLS=ON \
  > /tmp/rm-cmake-configure.log 2>&1 \
  || { echo "BUILD FAILED (cmake configure)"; tail -20 /tmp/rm-cmake-configure.log; exit 1; }

TARGETS="llvm-mc llc llvm-readobj llvm-objdump llvm-objcopy llvm-ar llvm-nm llvm-size llvm-strings lld"
[ "$WANT_CLANG" = 1 ] && TARGETS="$TARGETS clang"
cmake --build "$LLVM_BUILD" -j"$JOBS" --target $TARGETS \
  || { echo "BUILD FAILED (cmake --build)"; exit 1; }

echo "--- 工具链自检"
if ! "$RM_BIN/llvm-mc" --version 2>/dev/null | grep -qi 'rm'; then
  echo "ERROR: llvm-mc 不含 RM target"; exit 1
fi
echo "  llc:  $("$RM_BIN/llc" --version | sed -n 2p)"
echo "  mc:   $("$RM_BIN/llvm-mc" --version | sed -n 2p)"
echo "  lld:  $("$RM_BIN/ld.lld" --version)"
[ "$WANT_CLANG" = 1 ] && echo "  clang:$("$RM_BIN/clang" --version | head -1)"

if [ "$WANT_SIMS" = 1 ]; then
  echo "--- 4/4 重建模拟器 (rmsim)"
  ( cd RM-Tools/sim && \
    g++ -O2 -std=c++17 -Wall -Wextra -o rmsim sim.cpp ) \
    || { echo "BUILD FAILED (rmsim)"; exit 1; }
  echo "  rmsim OK: $(stat -c %s "$RMSIM") bytes"
  if [ -x _tools/spike-rm/build-rm-spike.sh ] || [ -f _tools/spike-rm/build-rm-spike.sh ]; then
    echo "  （spike-rm 需要 riscv-isa-sim 源码，按需另跑: bash _tools/spike-rm/build-rm-spike.sh）"
  fi
else
  echo "--- 4/4 跳过模拟器"
fi

t1=$(date +%s)
echo "==== BUILD OK  elapsed=$((t1-t0))s ===="
echo "下一步: bash _tools/smoke-test.sh"

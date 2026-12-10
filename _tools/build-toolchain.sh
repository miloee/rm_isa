#!/bin/bash
# RM 工具链完整构建：把 RM target 源码安装进官方 LLVM 23.1.7 源码树，
# 编译 llvm-mc / llc / ld.lld，然后重建两个 RM 模拟器（rmsim + spike-rm）。
#
# 用法: bash _tools/build-toolchain.sh [--no-sims]
# 环境变量: LLVM_SRC, LLVM_BUILD, JOBS
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
cd "$ROOT"

SRC=${LLVM_SRC:-/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src}
BUILD=${LLVM_BUILD:-/home/milo/rvv-alt/llvm-official/build-official}
JOBS=${JOBS:-$(nproc)}

echo "==== RM toolchain build ===="
echo "LLVM_SRC   = $SRC"
echo "LLVM_BUILD = $BUILD"
echo "JOBS       = $JOBS"

t0=$(date +%s)

echo "--- 1/3 安装 RM target 源码并编译 llvm-mc/llc/lld"
bash llvm-target/RM-mc/build-rm-lld.sh "$SRC" "$BUILD" || { echo "BUILD FAILED (llvm)"; exit 1; }

echo "--- 2/3 工具链自检"
if ! "$BUILD/bin/llvm-mc" --version 2>/dev/null | grep -qi 'rm'; then
  echo "ERROR: llvm-mc 不含 RM target"; exit 1
fi
echo "  llc:    $("$BUILD/bin/llc" --version | head -2 | tail -1)"
echo "  mc:     $("$BUILD/bin/llvm-mc" --version | head -2 | tail -1)"
echo "  lld:    $("$BUILD/bin/ld.lld" --version)"
echo "  targets: $("$BUILD/bin/llvm-mc" --version | grep -i 'RM' | head -1)"

if [ "${1:-}" != "--no-sims" ]; then
  echo "--- 3/3 重建模拟器 (rmsim + spike-rm)"
  ( cd RM-Tools/sim && g++ -O2 -std=c++17 -Wall -Wextra -o rmsim sim.cpp ) \
    || { echo "BUILD FAILED (rmsim)"; exit 1; }
  echo "  rmsim OK: $(stat -c %s RM-Tools/sim/rmsim) bytes"
  bash _tools/spike-rm/build-rm-spike.sh >/tmp/spike-rm-build.log 2>&1 \
    || { echo "BUILD FAILED (spike-rm)"; tail -20 /tmp/spike-rm-build.log; exit 1; }
  echo "  spike-rm OK: $(stat -c %s /home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike) bytes"
fi

t1=$(date +%s)
echo "==== BUILD OK  elapsed=$((t1-t0))s ===="

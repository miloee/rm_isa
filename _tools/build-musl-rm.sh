#!/bin/bash
# 用 RM 工具链构建 musl 静态库（单线程、无 tp 寄存器）。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
MUSL=${MUSL_SRC:-$ROOT/third_party/musl-1.2.5}
BIN=${RM_BIN:-/home/milo/rvv-alt/llvm-official/build-official/bin}
JOBS=${JOBS:-4}

CC_CMD="$BIN/clang --target=rm"

cd "$MUSL" || exit 1
make distclean >/dev/null 2>&1

echo "== configure =="
CC="$CC_CMD" \
AR="$BIN/llvm-ar" \
RANLIB="$BIN/llvm-ar s" \
NM="$BIN/llvm-nm" \
CFLAGS="-O2 -fno-strict-aliasing -w" \
./configure \
  --target=rm \
  --prefix=/usr \
  --disable-shared \
  --enable-static \
  --disable-debug \
  --disable-warnings \
  --disable-wrapper \
  2>&1 | tail -20

echo "== config.mak =="
grep -E '^(CC|AR|RANLIB|NM|CFLAGS|LDFLAGS|ARCH|CROSS_COMPILE)' config.mak 2>/dev/null

#!/bin/bash
# 拉取 RM 工具链的外部依赖（只做下载和解包，不编译）。
#
#   bash _tools/fetch-deps.sh            # LLVM 源码 + musl
#   bash _tools/fetch-deps.sh --llvm-only
#
# 依赖放在 $RM_ROOT/third_party/，不进 git（.gitignore 已排除）。
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/rm-env.sh"
rm_env_summary

TP="$RM_ROOT/third_party"
mkdir -p "$TP"
rc=0

fetch_llvm() {
  if [ -d "$LLVM_SRC/llvm" ]; then
    echo "[ok] LLVM 源码已存在: $LLVM_SRC"
    return 0
  fi
  local url="https://github.com/llvm/llvm-project/releases/download/llvmorg-$LLVM_VER/llvm-project-$LLVM_VER.src.tar.xz"
  echo "[..] 下载 LLVM $LLVM_VER 源码（约 130MB）"
  echo "     $url"
  if ! curl -fL --retry 3 -o "$TP/llvm-project-$LLVM_VER.src.tar.xz" "$url"; then
    echo "[!!] 下载失败。可以手动下载后放到 $TP/ 再重跑本脚本。"; return 1
  fi
  echo "[..] 解包"
  tar -xf "$TP/llvm-project-$LLVM_VER.src.tar.xz" -C "$TP" || return 1
  rm -f "$TP/llvm-project-$LLVM_VER.src.tar.xz"
  echo "[ok] $LLVM_SRC"
}

fetch_musl() {
  local ver=1.2.5
  if [ -d "$TP/musl-$ver" ]; then
    echo "[ok] musl 已存在: $TP/musl-$ver"
    return 0
  fi
  echo "[..] 下载 musl $ver"
  if ! curl -fL --retry 3 -o "$TP/musl-$ver.tar.gz" "https://musl.libc.org/releases/musl-$ver.tar.gz"; then
    echo "[!!] 下载失败（musl 只在做完整 libc 移植时需要，可以先跳过）"; return 1
  fi
  tar -xf "$TP/musl-$ver.tar.gz" -C "$TP" || return 1
  rm -f "$TP/musl-$ver.tar.gz"
  echo "[ok] $TP/musl-$ver"
}

fetch_llvm || rc=1
[ "${1:-}" = "--llvm-only" ] || fetch_musl || rc=1

echo "==== fetch-deps done (rc=$rc) ===="
echo "下一步: bash _tools/build-toolchain.sh"
exit $rc

#!/bin/bash
# RM 工具链的公共环境推导。所有构建/验收脚本都应该 source 它，而不是把
# 绝对路径写死——写死会让别人 clone 下来一条命令都跑不了。
#
# 可用环境变量覆盖：
#   RM_ROOT     仓库根目录（默认从本文件位置推导）
#   LLVM_SRC    LLVM 23.1.7 源码树（默认 $RM_ROOT/third_party/llvm-project-23.1.7.src）
#   LLVM_BUILD  LLVM 构建目录  （默认 $RM_ROOT/build/llvm）
#   RM_BIN      工具链 bin 目录（默认 $LLVM_BUILD/bin）
#   RMSIM       rmsim 模拟器   （默认 $RM_ROOT/RM-Tools/sim/rmsim）
#   RM_SPIKE    spike-rm       （默认 $RM_ROOT/RM-Tools/spike-rm/rm-spike）

: "${RM_ROOT:=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"
: "${LLVM_VER:=23.1.7}"
: "${LLVM_SRC:=$RM_ROOT/third_party/llvm-project-$LLVM_VER.src}"
: "${LLVM_BUILD:=$RM_ROOT/build/llvm}"
: "${RM_BIN:=$LLVM_BUILD/bin}"
: "${RMSIM:=$RM_ROOT/RM-Tools/sim/rmsim}"
: "${RM_SPIKE:=$RM_ROOT/RM-Tools/spike-rm/rm-spike}"
: "${JOBS:=$(nproc 2>/dev/null || echo 4)}"

export RM_ROOT LLVM_VER LLVM_SRC LLVM_BUILD RM_BIN RMSIM RM_SPIKE JOBS

rm_env_summary() {
  echo "RM_ROOT    = $RM_ROOT"
  echo "LLVM_SRC   = $LLVM_SRC"
  echo "LLVM_BUILD = $LLVM_BUILD"
  echo "RM_BIN     = $RM_BIN"
  echo "RMSIM      = $RMSIM"
  echo "JOBS       = $JOBS"
}

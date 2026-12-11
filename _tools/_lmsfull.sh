#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SRC=_tmp/malardalen-llc/lms-lms.ll
D=_tmp/lmsbis; rm -rf $D; mkdir -p $D
cp $SRC $D/full.ll
# 原样确认崩溃
$B/llc -mtriple=rm -O2 -filetype=obj $D/full.ll -o /dev/null >/dev/null 2>&1; echo "full rc=$?"
# 用 llvm-extract 尝试（若存在）
LE=/home/milo/rvv-alt/llvm-project/build/bin/llvm-extract
ls -l $LE 2>/dev/null | head -1
#!/bin/bash
# run-diff-all.sh：跑全部差分回归（rmsim vs spike-rm 逐寄存器 + 退出码对比）
#
#   bash _tools/spike-rm/run-diff-all.sh [图片目录...]
#
# 默认对比：手写测试 tests/*.img、逐指令差分 tests/insn/*.img、
#          llc 端到端 tests/llc/*.img、以及 RM-Compiler 既有 llc 镜像。
set -uo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
WS=$(cd "$HERE/../.." && pwd)
if [ "$#" -gt 0 ]; then
  DIRS=("$@")
else
  DIRS=("$HERE/tests" "$HERE/tests/insn" "$HERE/tests/llc" "$WS/RM-Compiler/build-llc")
fi
pass=0; fail=0
failed=()
for dir in "${DIRS[@]}"; do
  [ -d "$dir" ] || continue
  for img in "$dir"/*.img; do
    [ -f "$img" ] || continue
    if out=$(bash "$HERE/diff-test.sh" "$img" 2>&1); then
      pass=$((pass+1))
    else
      fail=$((fail+1)); failed+=("$img")
      echo "$out" | grep -m1 '^FAIL' || echo "FAIL $(basename "$img")"
    fi
  done
done
echo "==== diff-test: PASS=$pass FAIL=$fail ===="
if [ "$fail" -ne 0 ]; then
  printf '失败镜像:\n'; printf '  %s\n' "${failed[@]}"
  exit 1
fi
exit 0

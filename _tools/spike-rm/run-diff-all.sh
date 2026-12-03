#!/bin/bash
# run-diff-all.sh：跑全部回归镜像（rmsim vs spike-rm 逐寄存器对比）
#
#   bash _tools/spike-rm/run-diff-all.sh [图片目录...]
#
# 默认对比 _tools/spike-rm/tests/*.img 与 RM-Compiler/build-llc/*.img。
set -uo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
WS=$(cd "$HERE/../.." && pwd)
if [ "$#" -gt 0 ]; then
  DIRS=("$@")
else
  DIRS=("$HERE/tests" "$WS/RM-Compiler/build-llc")
fi
pass=0; fail=0; skip=0
for dir in "${DIRS[@]}"; do
  [ -d "$dir" ] || continue
  for img in "$dir"/*.img; do
    [ -f "$img" ] || continue
    if bash "$HERE/diff-test.sh" "$img"; then pass=$((pass+1)); else fail=$((fail+1)); fi
  done
done
echo "==== diff-test: PASS=$pass FAIL=$fail SKIP=$skip ===="
[ "$fail" -eq 0 ] && exit 0 || exit 1

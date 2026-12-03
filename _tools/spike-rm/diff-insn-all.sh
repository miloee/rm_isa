#!/bin/bash
# diff-insn-all.sh：对 gen-insn-tests.mjs 生成的全部逐指令镜像做 rmsim vs spike-rm 对比。
#   逐镜像只报一行结果；失败镜像列表在最后输出（可用 diff-test.sh 单独复现）。
#
#   bash _tools/spike-rm/diff-insn-all.sh
set -uo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
DIR="$HERE/tests/insn"
pass=0; fail=0
failed=()
for img in "$DIR"/*.img; do
  [ -f "$img" ] || continue
  if out=$(bash "$HERE/diff-test.sh" "$img" 2>&1); then
    pass=$((pass+1))
  else
    fail=$((fail+1))
    failed+=("$img")
    echo "$out" | grep -m1 '^FAIL' || echo "FAIL $(basename "$img")"
  fi
done
echo "==== 逐指令差分: PASS=$pass FAIL=$fail ===="
if [ "$fail" -ne 0 ]; then
  printf '失败镜像:\n'
  printf '  %s\n' "${failed[@]}"
  exit 1
fi
exit 0

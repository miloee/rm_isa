#!/bin/bash
# M5：C 差分套件在 -O1/-O3/-Os 下的完整回归（每个级别都必须真成功）
set -uo pipefail
cd /mnt/d/dsh_workspace
fail=0
for o in O1 O3 Os; do
  if CSUITE_OPT=$o timeout 300 bash _tools/m5-c-suite-opt.sh > "_tmp/csuite-$o.log" 2>&1; then
    echo "[$o] $(grep 'PASS=' "_tmp/csuite-$o.log" | tail -1)"
  else
    echo "[$o] FAIL"
    tail -5 "_tmp/csuite-$o.log"
    fail=$((fail+1))
  fi
done
echo "==== C suite levels: FAIL=$fail ===="
[ "$fail" = "0" ]

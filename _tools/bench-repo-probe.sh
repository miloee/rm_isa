#!/bin/bash
# 探测候选基准上游仓库：默认分支 / 体积 / 描述
set -uo pipefail
repos=(
  "embench/embench-iot"
  "embench/embench2"
  "embecosm/beebs"
  "manyfingers/beebs"
  "mageec/beebs"
  "embecosm/mibench"
  "mcmenaminadrian/taclebench-riscv-baremetal"
  "robertoxmed/tacle-bench-instrumented"
  "TRDDC-TUM/wcet-benchmarks"
  "Szpilman2/WCET-BCET-Malardalen"
  "renbin/scimark2"
  "zlim/scimark2"
  "Mbed-TLS/mbedtls"
)
for r in "${repos[@]}"; do
  echo "== $r"
  curl -s --max-time 15 "https://api.github.com/repos/$r" \
  | python3 -c 'import sys,json
try:
    d=json.load(sys.stdin)
    if "default_branch" in d:
        print("  branch:", d.get("default_branch"), "| size:", d.get("size"), "KB | desc:", (d.get("description") or "")[:60])
    else:
        print("  msg:", d.get("message"))
except Exception as e:
    print("  parse error:", e)'
done

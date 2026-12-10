#!/bin/bash
# 探测六类基准套件上游仓库可达性与默认分支
set -uo pipefail
repos=(
  "embench/embench-iot"
  "embecosm/beebs"
  "tacle-bench/taclebench"
  "Malardalen/WCETBench"
  "renbin/scimark2"
  "Mbed-TLS/mbedtls"
)
for r in "${repos[@]}"; do
  echo "== $r"
  curl -s --max-time 15 "https://api.github.com/repos/$r" \
    | python3 -c 'import sys,json
try:
    d=json.load(sys.stdin)
    print("  default_branch:", d.get("default_branch"), "| size:", d.get("size"), "| msg:", d.get("message"))
except Exception as e:
    print("  parse error:", e)'
done

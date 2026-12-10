#!/bin/bash
# 拉取轻量基准上游源码到 benchmarks/<suite>/upstream（仅源码归档，不进交付编译路径）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
fetch() {
  local repo="$1" branch="$2" suite="$3"
  local dest="$ROOT/benchmarks/$suite/upstream"
  mkdir -p "$dest"
  local tmp="$ROOT/_tmp/${suite}.tar.gz"
  rm -f "$tmp"
  echo "== fetch $repo ($branch) -> $suite"
  local ok=0
  for attempt in 1 2 3; do
    if curl -sL --max-time 120 -o "$tmp" "https://codeload.github.com/$repo/tar.gz/refs/heads/$branch"; then
      [ -s "$tmp" ] && { ok=1; break; }
    fi
    echo "  attempt $attempt failed"; sleep 2
  done
  if [ "$ok" = "0" ]; then echo "  RESULT: FAIL $suite"; return 1; fi
  tar -xzf "$tmp" -C "$dest" --strip-components=1
  rm -f "$tmp"
  echo "  files: $(find "$dest" -type f | wc -l)"
}

fetch "embench/embench-iot"        "master" "embench-iot"
fetch "mageec/beebs"                "master" "beebs"
fetch "mcmenaminadrian/taclebench-riscv-baremetal" "master" "taclebench"
fetch "Szpilman2/WCET-BCET-Malardalen" "main"  "malardalen"
echo "DONE"

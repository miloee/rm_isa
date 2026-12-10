#!/bin/bash
# 盘点各基准上游目录结构与 C 源文件
set -uo pipefail
ROOT=/mnt/d/dsh_workspace/benchmarks
for s in embench-iot beebs taclebench malardalen scimark2; do
  echo "===== $s ====="
  find "$ROOT/$s/upstream" -maxdepth 2 -type d | sort | head -25
  echo "  -- C files: $(find "$ROOT/$s/upstream" -name '*.c' | wc -l)"
done

#!/bin/bash
ROOT=/mnt/d/dsh_workspace/benchmarks
for s in embench-iot beebs taclebench malardalen scimark2; do
  n=$(find "$ROOT/$s/upstream" -type f | wc -l)
  c=$(find "$ROOT/$s/upstream" -name '*.c' | wc -l)
  echo "$s: $n files, $c C"
done
echo "--- gitignore benchmarks rules ---"
grep -n "benchmark\|upstream\|_tmp" /mnt/d/dsh_workspace/.gitignore || true

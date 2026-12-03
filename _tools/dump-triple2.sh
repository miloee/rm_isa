#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
for n in 1208 1978 2089 2189 2389 2711; do
  echo "=== context before $n ==="
  start=$((n-40)); [ $start -lt 1 ] && start=1
  sed -n "${start},$((n+8))p" lib/TargetParser/Triple.cpp | grep -E '^[A-Za-z_].*\(|^enum |case Triple::lanai|case llvm::Triple::lanai' | tail -6
done

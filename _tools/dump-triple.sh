#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
for n in 60 320 710 860 1208 1978 2089 2189 2389 2711; do
  echo "=== around line $n ==="
  sed -n "${n},$((n+16))p" lib/TargetParser/Triple.cpp
done

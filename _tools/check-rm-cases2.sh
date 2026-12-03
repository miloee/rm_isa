#!/bin/bash
cd /home/milo/rvv-alt/llvm-project
for n in 2049 2082 2199 2727; do
  echo "=== line $n ==="
  sed -n "$((n-12)),$((n+6))p" llvm/lib/TargetParser/Triple.cpp
done
echo "=== find ELF injection ==="
grep -n 'return Triple::ELF;' llvm/lib/TargetParser/Triple.cpp | head

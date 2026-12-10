#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in _tmp/linpack-llc/linpack.elf _tmp/lp-dyn3/linpack.rv.elf; do
  echo "=== $f"
  $B/llvm-readobj --symbols "$f" 2>/dev/null | grep -E "Name: " | grep -E "second|rm_write|main|_start" | head -8
done

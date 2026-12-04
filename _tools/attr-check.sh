#!/bin/bash
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in _tmp/cmpbench/rt.rv.o _tmp/cmpbench/start.rv.o _tmp/cmpbench/core_main.rv.o; do
  echo "== $f"
  $BIN/llvm-readobj --file-header "$f" | grep -i flag
done

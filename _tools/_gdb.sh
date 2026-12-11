#!/bin/bash
which gdb || echo "no gdb"
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
if which gdb >/dev/null; then
  gdb -q -batch -ex run -ex bt -ex quit --args $B/llc -mtriple=rm -O2 -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null 2>&1 | grep -E "^#[0-9]+" | head -20
fi
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 _tmp/sintest/m.ll -o - 2>/dev/null | sed -n '/^sin:/,/Lfunc_end/p' | tail -40
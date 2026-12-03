#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
"$CLANG" -O2 -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/_tmp/atomic/a.c -o /tmp/a.ll
"$BIN/llc" -mtriple=rm -O2 -print-after-all /tmp/a.ll -o /dev/null 2>/tmp/pa.log >/dev/null || true
grep -n 'AtomicExpand' /tmp/pa.log | head -3
awk '/IR Dump After Atomic Expand/{f=1} f' /tmp/pa.log | head -40

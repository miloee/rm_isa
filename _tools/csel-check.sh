#!/bin/bash
cd /mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$CLANG -O2 -fno-builtin -S -emit-llvm _tmp/csel.c -o _tmp/csel.ll || exit 1
$BIN/llc -mtriple=rm -O2 _tmp/csel.ll -o _tmp/csel.s || exit 1
echo '--- csel occurrences:'; grep -cE 'csel' _tmp/csel.s
echo '--- f:'; sed -n '/^f:/,/Lfunc_end/p' _tmp/csel.s

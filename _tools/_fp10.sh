#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
echo "=== ts.ll IR 层面（clang -O2 会不会合成 truncstore）:"
cat $D/ts.ll
echo "=== RM 全 asm:"; $B/llc -mtriple=rm -O2 $D/ts.ll -o - 2>&1 | sed -n '/^st:/,/Lfunc_end/p'
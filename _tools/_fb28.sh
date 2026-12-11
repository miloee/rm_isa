#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
$B/llc -mtriple=rm -O2 $D/fb-O2.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' > _tmp/fbm.s
wc -l _tmp/fbm.s
grep -nE "r18" _tmp/fbm.s | head -25
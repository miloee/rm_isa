#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
echo "=== filterbank_main 里所有 r18 立即数偏移:"
$B/llc -mtriple=rm -O2 $D/fb-O2.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' | grep -oE "\(r18\)" | wc -l
$B/llc -mtriple=rm -O2 $D/fb-O2.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' | grep -oE "[-0-9]+\(r18\)" | sort -u | head -30
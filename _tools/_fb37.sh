#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
$B/llc -mtriple=rm -O2 $D/filterbank-filterbank.ll -o $D/fb-fix.s 2>/dev/null
echo "=== asm 里的大偏移:"
sed -n '/^filterbank_main:/,/Lfunc_end/p' $D/fb-fix.s | grep -E "r18|lu12i r4|add r4" | head -12
echo "=== obj:"
$B/llc -mtriple=rm -O2 -filetype=obj $D/filterbank-filterbank.ll -o $D/fb-fix.o 2>/dev/null
$B/llvm-objdump -d --triple=rm $D/fb-fix.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | head -20
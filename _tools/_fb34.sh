#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
echo "=== compile same .ll to ASM:"
$B/llc -mtriple=rm -O2 $D/filterbank-filterbank.ll -o $D/same.s 2>/dev/null
sed -n '/^filterbank_main:/,/Lfunc_end/p' $D/same.s | grep -E "r18" | head -8
echo "=== compile same .ll to OBJ:"
$B/llc -mtriple=rm -O2 -filetype=obj $D/filterbank-filterbank.ll -o $D/same.o 2>/dev/null
$B/llvm-objdump -d --triple=rm $D/same.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | grep -E "r18" | head -8
echo "=== obj 里的完整 main:"
$B/llvm-objdump -d --triple=rm $D/same.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | head -30
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
$B/llc -mtriple=rm -O2 -filetype=obj $D/filterbank-filterbank.ll -o $D/fbnow.o 2>&1|head -2
$B/llvm-objdump -d --triple=rm $D/fbnow.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | grep -E "r18" | head -8
echo "=== 旧 .o 里的同一段（时间 00:49）："
$B/llvm-objdump -d --triple=rm $D/filterbank-filterbank.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | head -12
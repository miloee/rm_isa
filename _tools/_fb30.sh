#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
echo "=== fb-O2.ll -> asm 中的 r18 负偏移:"
$B/llc -mtriple=rm -O2 $D/fb-O2.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' | grep -E "r18" | head -12
echo "=== 与 fb2.ll 的 IR 差异:"
diff <(cat $D/fb-O2.ll) <(cat $D/fb2.ll) | head -5
echo "=== 现有 filterbank-filterbank.o 的 filterbank_main:"
$B/llvm-objdump -d --triple=rm $D/filterbank-filterbank.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | grep -E "r18" | head -12
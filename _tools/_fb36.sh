#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
rm -f /tmp/x.s /tmp/x.o
$B/llc -mtriple=rm -O2 $D/filterbank-filterbank.ll -o /tmp/x.s 2>/dev/null
$B/llc -mtriple=rm -O2 -filetype=obj $D/filterbank-filterbank.ll -o /tmp/x.o 2>/dev/null
echo "asm frame offset:"; sed -n '/^filterbank_main:/,/Lfunc_end/p' /tmp/x.s | grep -E "addi r4, r18|sd r8, "
echo "obj frame offset:"; $B/llvm-objdump -d --triple=rm /tmp/x.o 2>/dev/null | sed -n '/<filterbank_main>:/,/<filterbank_init>/p' | grep -E "r18, -|4120"
echo "=== md5 of both .ll compile runs:"
$B/llc -mtriple=rm -O2 -filetype=obj $D/filterbank-filterbank.ll -o /tmp/x2.o 2>/dev/null; md5sum /tmp/x.o /tmp/x2.o
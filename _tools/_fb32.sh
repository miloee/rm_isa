#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
echo "=== diff filterbank-filterbank.ll vs fb2.ll:"
diff $D/filterbank-filterbank.ll $D/fb2.ll | head -20
echo "=== 直接用 filterbank-filterbank.ll 编译看偏移:"
$B/llc -mtriple=rm -O2 $D/filterbank-filterbank.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' | grep -E "r18" | head -12
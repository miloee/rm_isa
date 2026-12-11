#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== 0x120c0..0x120e8:"
$B/llvm-objdump -d --triple=rm --start-address=0x120b0 --stop-address=0x120f0 $D/matrix1.elf 2>/dev/null | head -20
echo "=== 找人 exit 的调用点（jal 到 0x120d0）:"
$B/llvm-objdump -d --triple=rm $D/matrix1.elf 2>/dev/null | grep -n "120d0" | head -10
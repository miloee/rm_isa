#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-nm -n $D/matrix1.elf 2>/dev/null | head -30
echo "=== who references 0x120d0? 看 exit 符号"
$B/llvm-nm $D/matrix1.elf 2>/dev/null | grep -i "exit\|printf\|kmain\|main"
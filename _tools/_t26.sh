#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== RV main: calls to strcpy/strcmp"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | sed -n '/<main>:/,/^$/p' | grep -nE "strcpy|strcmp|jal|call" | head -12
echo "=== RV strcpy disasm"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | sed -n '/<strcpy>:/,/^$/p' | head -12

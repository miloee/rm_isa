#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== RV main 里引用 0x800010b0 (strcpy) 的地方:"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | sed -n '/<main>:/,/^$/p' | grep -n "800010b0" | head
echo "=== RV main 前 40 条:"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | sed -n '/<main>:/,/^$/p' | sed -n '2,30p'

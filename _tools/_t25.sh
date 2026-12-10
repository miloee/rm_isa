#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== symbols near 0x11800-0x11850"
$B/llvm-objdump -t _tmp/cmpbench/dhrystone.rm.elf 2>/dev/null | awk '$1!="" {print}' | grep -E "^0000000000011[789]" | sort | head -12
echo "=== 反汇编 0x117f0-0x11850"
$B/llvm-objdump -d --no-show-raw-insn --start-address=0x117f0 --stop-address=0x11850 _tmp/cmpbench/dhrystone.rm.elf 2>/dev/null | sed -n '5,40p'

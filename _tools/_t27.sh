#!/bin/bash
cd /mnt/d/dsh_workspace
grep -c "strcpy" RM-Compiler/build/dhry_pack_1.ll RM-Compiler/build/dhry_pack_2.ll 2>/dev/null
echo "--- 定义与调用："
grep -n "strcpy" RM-Compiler/build/dhry_pack_1.ll | head -6
grep -n "strcpy" RM-Compiler/build/dhry_pack_2.ll | head -3
echo "--- RM 二进制里谁调用 strcpy："
/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rm.elf 2>/dev/null | grep -B2 "<strcpy>" | head -12

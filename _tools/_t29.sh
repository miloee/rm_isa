#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== RV 汇编里的 strcpy 调用:"
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=asm RM-Compiler/build/dhry_pack_1.ll -o - 2>/dev/null | grep -c "call.*strcpy"
echo "=== RM 汇编里的 strcpy 调用:"
$B/llc -mtriple=rm -O2 -filetype=asm RM-Compiler/build/dhry_pack_1.ll -o - 2>/dev/null | grep -c "jal.*strcpy\|call.*strcpy"

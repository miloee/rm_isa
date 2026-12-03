#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV
grep -rn 'RegisterMCDisassembler\|createRISCVDisassembler' --include=*.cpp . | head
echo '=== disassembler create func ==='
grep -n 'createRISCVDisassembler' -A8 MCTargetDesc/RISCVMCTargetDesc.cpp
echo '=== disassembler decode funcs ==='
sed -n '80,120p' Disassembler/RISCVDisassembler.cpp

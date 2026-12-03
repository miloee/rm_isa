#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/Disassembler/RISCVDisassembler.cpp
grep -n 'GET_DISASSEMBLER_TABLE\|GenDisassemblerTables' $f
sed -n '/#define GET_DISASSEMBLER_TABLE/,+3p' $f
grep -n 'namespace llvm\|^}' $f | head -5
echo '=== decodeInstruction call signature (from generated) ==='
grep -rn 'decodeInstruction' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCDisassembler/MCDisassembler.h /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCDisassembler/*.h | head -5

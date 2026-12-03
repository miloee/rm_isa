#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
grep -rn 'OPC_Decode\|enum DecodeStatus' include/llvm/MC/ | head -8
echo '=== RISCV disassembler includes ==='
sed -n '1,35p' lib/Target/RISCV/Disassembler/RISCVDisassembler.cpp | grep include

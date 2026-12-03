#!/bin/bash
grep -n 'DecodeStatus' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/Disassembler/RISCVDisassembler.cpp | head -5
echo '--- MCDisassembler class context for DecodeStatus ---'
sed -n '95,125p' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCDisassembler/MCDisassembler.h
echo '--- generated inc 1385-1400 ---'
sed -n '1385,1402p' /home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM/Disassembler/../RMGenDisassemblerTables.inc

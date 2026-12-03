#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/Disassembler/RISCVDisassembler.cpp
sed -n '40,80p' $f
echo '=== decoder class ==='
grep -n 'class RISCVDisassembler\|decodeInstruction\|DecodeStatus getInstruction' $f | head
sed -n '/class RISCVDisassembler/,/};/p' $f | head -30

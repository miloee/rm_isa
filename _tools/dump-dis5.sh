#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/Disassembler/RISCVDisassembler.cpp
sed -n '460,500p' $f
echo '=== generated table head ==='
g=$('/bin/ls' /home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenDisassemblerTables.inc 2>/dev/null)
echo "file: $g"
head -20 $g 2>/dev/null
grep -n 'decodeInstruction' $g 2>/dev/null | head -3

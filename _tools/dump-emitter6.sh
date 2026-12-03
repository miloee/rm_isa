#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCCodeEmitter.cpp
sed -n '/unsigned RISCVMCCodeEmitter::getMachineOpValue/,/^}/p' $f
echo '--- getReg / MRI refs ---'
grep -n 'MRI\|MCRegisterInfo' $f | head -5

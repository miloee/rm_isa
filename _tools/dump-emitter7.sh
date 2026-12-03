#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCCodeEmitter.cpp
grep -n 'getMachineOpValue' $f | head
sed -n '/getMachineOpValue(const MCInst/,/^}/p' $f | head -40

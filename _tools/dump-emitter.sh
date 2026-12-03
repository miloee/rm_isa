#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenMCCodeEmitter.inc
ls -la $f 2>/dev/null
grep -n 'getBinaryCodeForInstr\|namespace' $f 2>/dev/null | head -5
echo '=== how RISCV cpp declares emitter class ==='
sed -n '1,80p' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCCodeEmitter.cpp
echo '=== include line ==='
grep -n 'GetMCCodeEmitter\|GenMCCodeEmitter' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCCodeEmitter.cpp

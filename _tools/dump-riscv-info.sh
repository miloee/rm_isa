#!/bin/bash
echo '=== RISCV MCTargetDesc includes ==='
grep -n 'GET_INSTRINFO' -B2 -A2 /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCTargetDesc.cpp
echo '=== RISCVGenInstrInfo MC_DESC start ==='
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenInstrInfo.inc
n=$(grep -n '#ifdef GET_INSTRINFO_MC_DESC' $f | cut -d: -f1)
sed -n "${n},$((n+12))p" $f

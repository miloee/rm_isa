#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc
sed -n '55,110p' RISCVMCTargetDesc.cpp
echo '--- printer ---'
sed -n '165,190p' RISCVMCTargetDesc.cpp
echo '--- emitter ---'
grep -n 'createRISCVMCInstPrinter\|createRISCVAsmBackend\|createRISCVELFObjectWriter\|createRISCVMCSubtargetInfo\|createRISCVMCInstrInfo\|RegisterMC' RISCVMCTargetDesc.cpp
echo '--- object writer registration area ---'
sed -n '/LLVMInitializeRISCVTargetMC/,/^}/p' RISCVMCTargetDesc.cpp | head -40

#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
echo '=== MCAsmBackend ctor & virtuals ==='
grep -n 'MCAsmBackend(' -A8 include/llvm/MC/MCAsmBackend.h | head -20
grep -n 'virtual' include/llvm/MC/MCAsmBackend.h | head -20
echo '=== RISCV backend ctor ==='
sed -n '/class RISCVAsmBackend : public MCAsmBackend/,/};/p' lib/Target/RISCV/MCTargetDesc/RISCVAsmBackend.cpp | head -40

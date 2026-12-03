#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc
grep -n 'static MCAsmInfo \*create\|static MCInstPrinter \*create\|static MCCodeEmitter \*create\|createRISCVAsmBackend(\|static MCSubtargetInfo \*create\|MCObjectTargetWriter' RISCVMCTargetDesc.cpp | head -20
echo '--- backend signature ---'
grep -n 'createRISCVAsmBackend' -A3 RISCVAsmBackend.cpp | head -8
echo '--- ELF writer ---'
grep -n 'createRISCVELFObjectWriter' -A6 RISCVELFObjectWriter.cpp | head -10

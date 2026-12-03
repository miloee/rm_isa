#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
echo '=== RegisterAsmPrinter / AsmPrinterCtorTy ==='
grep -n 'AsmPrinterCtorTy\|RegisterAsmPrinter' include/llvm/MC/TargetRegistry.h | head -6
echo '=== how AsmPrinter is created in TargetPassConfig ==='
grep -rn 'createAsmPrinter\|AsmPrinterCtor' lib/CodeGen/TargetPassConfig.cpp lib/CodeGen/AsmPrinter/AsmPrinter.cpp | head -8
echo '=== example target registration (LANAI) ==='
grep -rn 'RegisterAsmPrinter' lib/Target/Lanai/*.cpp lib/Target/Lanai/*/*.cpp | head -3
echo '=== LanaiAsmPrinter ctor ==='
grep -n 'LanaiAsmPrinter(' -A4 lib/Target/Lanai/LanaiAsmPrinter.h

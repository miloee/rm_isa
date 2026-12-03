#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
sed -n '168,182p' include/llvm/MC/TargetRegistry.h
echo '=== RegisterAsmPrinter template ==='
sed -n '1340,1370p' include/llvm/MC/TargetRegistry.h
echo '=== LanaiAsmPrinter ctor ==='
grep -n 'LanaiAsmPrinter(' -A6 lib/Target/Lanai/LanaiAsmPrinter.h
echo '=== LanaiAsmPrinter registration area ==='
sed -n '240,260p' lib/Target/Lanai/LanaiAsmPrinter.cpp

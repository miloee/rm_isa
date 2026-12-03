#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC
echo '=== MCAsmInfoELF ==='
sed -n '1,80p' MCAsmInfoELF.h
echo '=== MCELFObjectTargetWriter getRelocType ==='
grep -n 'getRelocType' -B3 -A3 MCELFObjectTargetWriter.h
echo '=== MCAsmInfoELF ctor impl ==='
grep -n 'MCAsmInfoELF::MCAsmInfoELF' -A3 /home/milo/rvv-alt/llvm-project/llvm/lib/MC/MCAsmInfoELF.cpp

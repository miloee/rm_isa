#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCELFObjectWriter.h
grep -n 'Reloc\|virtual' $f | head -30
echo '--- class MCELFObjectTargetWriter ---'
sed -n '/class MCELFObjectTargetWriter/,/};/p' $f | head -60

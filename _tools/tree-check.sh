#!/bin/bash
for T in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src /home/milo/rvv-alt/llvm-project; do
  echo "== $T"
  if [ -f "$T/llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def" ]; then
    echo "  RM.def PCREL_32: $(grep -c PCREL_32 $T/llvm/include/llvm/BinaryFormat/ELFRelocs/RM.def)"
  else echo '  RM.def missing'; fi
  if [ -f "$T/llvm/lib/Object/RelocationResolver.cpp" ]; then
    echo "  resolver supportsRM: $(grep -c supportsRM $T/llvm/lib/Object/RelocationResolver.cpp)"
  fi
  if [ -f "$T/lld/ELF/Arch/RM.cpp" ]; then
    echo "  lld RM.cpp PCREL_32: $(grep -c PCREL_32 $T/lld/ELF/Arch/RM.cpp)"
  else echo '  lld RM.cpp missing'; fi
  if [ -f "$T/llvm/lib/Target/RM/MCTargetDesc/RMELFObjectWriter.cpp" ]; then
    echo "  writer PCREL_32: $(grep -c PCREL_32 $T/llvm/lib/Target/RM/MCTargetDesc/RMELFObjectWriter.cpp)"
  fi
done

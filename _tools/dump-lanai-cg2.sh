#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai
for f in LanaiInstrInfo.h LanaiSubtarget.h LanaiRegisterInfo.h LanaiFrameLowering.h LanaiMCInstLower.h LanaiAsmPrinter.h LanaiTargetMachine.h LanaiTargetObjectFile.h LanaiISelLowering.h; do
  echo "===== $f ====="; sed -n '10,120p' $d/$f
done

#!/bin/bash
d=/home/milo/rvv-alt/RM-lanai-old-20261203
for f in RMTargetMachine.h RMSubtarget.h RMRegisterInfo.h RMFrameLowering.h RMInstrInfo.h RMISelLowering.h RMAsmPrinter.h; do
  echo "===== $f ====="; sed -n '1,90p' $d/$f
done

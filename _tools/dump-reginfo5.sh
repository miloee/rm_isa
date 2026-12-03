#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
wc -l $d/RMGenRegisterInfo.inc $d/RMGenRegisterInfoHeader.inc $d/RMGenRegisterInfoTargetDesc.inc 2>/dev/null
grep -n 'class RMGenRegisterInfo' -A12 $d/RMGenRegisterInfoHeader.inc | head -18
grep -n 'RMGenRegisterInfo(' $d/RMGenRegisterInfoHeader.inc | head -3

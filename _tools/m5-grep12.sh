#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/AArch64
grep -rn 'SDT_AArch64Call' $S | head -5
grep -rn 'def AArch64call' -A4 $S/AArch64InstrInfo.td $S/AArch64ISelLowering.h 2>/dev/null | head -10
grep -rn 'def SDT_AArch64Call' -A4 $S/*.td | head -8

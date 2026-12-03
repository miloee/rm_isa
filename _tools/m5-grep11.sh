#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target
grep -n 'getRegisterMask' -B3 -A6 $S/AArch64/AArch64ISelLowering.cpp | head -30
echo '--- SDT CALL defs'; grep -rn 'def SDT_.*Call' $S/AArch64/AArch64ISelLowering.h $S/AArch64/AArch64InstrInfo.td 2>/dev/null | head -5

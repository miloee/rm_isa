#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
sed -n '395,420p' "$S/include/llvm/MC/MCRegisterInfo.h"
grep -rn 'void InitRMRegisterInfo' -A6 /home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfo.inc | head -10

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
sed -n '480,495p' "$S/include/llvm/MC/MCRegisterInfo.h"
grep -n 'RA' /home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfo.inc 2>/dev/null | grep -iE 'RegInfo|InitMCReg' | head -4
grep -n 'InitMCRegisterInfo' /home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfo.inc | head -3
grep -n 'RegInfo' /home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfo.inc | head -5

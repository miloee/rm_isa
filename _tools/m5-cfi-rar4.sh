#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'RAReg' "$S/include/llvm/MC/MCRegisterInfo.h" | head -10
grep -rn 'RAReg' "$S/lib/MC/MCRegisterInfo.cpp" | head -10
grep -rn 'isRARegister\|ReturnAddress' "$S/include/llvm/Target/Target.td" | head -6

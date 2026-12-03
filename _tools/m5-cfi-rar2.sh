#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/MC/MCRegisterInfo.h
grep -n 'getRARegister\|RARegister' "$S" | head -8
grep -rn 'RARegister' /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/MC/MCRegisterInfo.cpp /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/utils/TableGen/Common/CodeGenRegisters.cpp 2>/dev/null | head -8

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/CodeGen/MachineRegisterInfo.h
grep -n 'addLiveIn' -A6 "$S" | head -20

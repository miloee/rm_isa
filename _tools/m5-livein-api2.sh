#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/CodeGen/MachineFunction.h
grep -n 'addLiveIn\|LiveIn' "$S" | head -10

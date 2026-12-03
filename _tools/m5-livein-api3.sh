#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/MachineFunction.cpp
grep -n 'MachineFunction::addLiveIn' -A 10 "$S"

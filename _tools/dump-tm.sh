#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
grep -n 'CodeGenTargetMachineImpl(' -A6 include/llvm/CodeGen/CodeGenTargetMachineImpl.h | head -12
echo '--- LanaiTM ctor ---'
grep -n 'LanaiTargetMachine::LanaiTargetMachine' -A10 lib/Target/Lanai/LanaiTargetMachine.cpp | head -14

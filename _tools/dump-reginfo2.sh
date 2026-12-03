#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenRegisterInfo.inc
grep -n 'GPRRegClass' $f | head -5
echo '--- includes in RISCVISelLowering ---'
head -40 /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/RISCVISelLowering.cpp | grep -n include
echo '--- RISCVMCTargetDesc.h reg class decl ---'
grep -n 'RegClass\|GET_REGINFO' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCTargetDesc.h | head -8

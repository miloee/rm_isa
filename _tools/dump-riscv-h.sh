#!/bin/bash
grep -n 'GET_INSTRINFO\|GenInstrInfo' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCTargetDesc.h
echo '--- RM MCTargetDesc.h ours has? ---'
grep -n 'GET_INSTRINFO' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RM/MCTargetDesc/RMMCTargetDesc.h

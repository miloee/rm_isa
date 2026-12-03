#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'addCFIInstruction' "$S/lib/Target/RISCV/RISCVFrameLowering.cpp" | head -4
grep -rn 'addCFIInstruction' "$S/include/llvm/CodeGen/MachineFunction.h" | head -3
grep -n 'static MCCFIInstruction cfi' "$S/include/llvm/MC/MCDwarf.h" | head -12

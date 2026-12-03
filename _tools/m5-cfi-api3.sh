#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'static MCCFIInstruction' "$S/include/llvm/MC/MCDwarf.h" | head -30
grep -rn 'addFrameInstruction\|frameInstructions' "$S/include/llvm/CodeGen/MachineFunction.h" | head -5
grep -rn 'addFrameInstruction' "$S/lib/Target/RISCV/RISCVFrameLowering.cpp" | head -4

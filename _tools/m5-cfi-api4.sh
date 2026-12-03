#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'CFI_INSTRUCTION' "$S/lib/Target/RISCV/RISCVFrameLowering.cpp" | head -3
grep -rn 'addCFIInstruction' "$S/lib" | head -5
grep -rn 'FrameInstructions\|addFrameInstruction' "$S/include/llvm/CodeGen/MachineFrameInfo.h" "$S/include/llvm/CodeGen/MachineFunction.h" | head -6

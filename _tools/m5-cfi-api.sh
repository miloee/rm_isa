#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'ExceptionHandling::DwarfCFI' "$S/lib/Target/RISCV/MCTargetDesc/RISCVMCAsmInfo.cpp" "$S/lib/Target/AArch64/MCTargetDesc/AArch64MCAsmInfo.cpp" | head -4
grep -rn 'cfiDefCfaOffset\|cfiDefCfaRegister\|cfiOffset(' "$S/include/llvm/MC/MCDwarf.h" | head -6
grep -rn 'addCFIInstruction' "$S/include/llvm/CodeGen/MachineFrameInfo.h" | head -4

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'setExceptionsType\|ExceptionModel' "$S/lib/CodeGen/TargetMachine.cpp" "$S/lib/CodeGen/LLVMTargetMachine.cpp" | head -8
grep -rn 'ExceptionsType =' "$S/lib/MC/MCAsmInfo.cpp" "$S/lib/MC/MCAsmInfoELF.cpp" 2>/dev/null | head -6
grep -rn 'ExceptionModel' "$S/include/llvm/Target/TargetOptions.h" | head -5

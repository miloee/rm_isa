#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'setExceptionsType' "$S/lib/CodeGen" | head -6
grep -rn 'initAsmInfo' -A25 "$S/lib/CodeGen/CodeGenTargetMachineImpl.cpp" 2>/dev/null | head -35

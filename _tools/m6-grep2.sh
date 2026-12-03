#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'setLibcallName(' "$S/lib/Target" | head -8
grep -rn 'setLibcallImpl(' "$S/lib/Target" | head -8
grep -rn 'namespace RTLIB' -A 40 "$S/include/llvm/CodeGen/RuntimeLibcalls.def" 2>/dev/null | head -5

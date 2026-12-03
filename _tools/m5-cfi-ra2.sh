#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen
grep -rn 'ReturnAddressRegister' "$S" | head -8
grep -rn 'ReturnAddressRegister' /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/MC/MCDwarf.h | head -5

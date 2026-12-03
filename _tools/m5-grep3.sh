#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'EM_RISCV' $S/lib/Object/RelocationResolver.cpp
grep -n 'supportsRISCV' -B2 -A2 $S/lib/Object/RelocationResolver.cpp | head -20

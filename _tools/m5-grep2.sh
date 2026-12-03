#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'static uint64_t resolveRISCV\|case EM_RISCV\|static uint64_t resolve' $S/lib/Object/RelocationResolver.cpp | head -20
grep -n 'resolveRISCV' -A 25 $S/lib/Object/RelocationResolver.cpp | sed -n '1,40p'

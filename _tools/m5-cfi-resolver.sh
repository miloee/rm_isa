#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Object/RelocationResolver.cpp
grep -n 'R_RM_PCREL_32' "$S" | head -5
grep -n 'supportsRM' "$S" | head -3

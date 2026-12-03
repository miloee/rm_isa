#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'UnknownAddress' $S/lib/Object/RelocationResolver.cpp | head -5
grep -rn 'UnknownAddressType' $S/include/llvm/Object/RelocationResolver.h | head -3

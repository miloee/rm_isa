#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/MC/MCAsmInfo.h
grep -n 'getExceptionHandlingType\|ExceptionsType' -B2 -A6 "$S" | head -20

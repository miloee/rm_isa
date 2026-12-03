#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/CodeGen/TargetLowering.h
grep -n 'LibcallName\|setLibcall' "$S" | head -10

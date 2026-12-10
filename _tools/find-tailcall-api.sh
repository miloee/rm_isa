#!/bin/bash
F=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/CodeGen/TargetLowering.h
grep -n -i "tailcall" $F | head -20

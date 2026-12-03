#!/bin/bash
grep -n 'TargetLowering(const TargetMachine' -A4 /home/milo/rvv-alt/llvm-project/llvm/include/llvm/CodeGen/TargetLowering.h | head -8
grep -n 'getRegisterBitWidth' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/CodeGen/BasicTTIImpl.h | head -3

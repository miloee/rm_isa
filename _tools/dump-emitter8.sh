#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/MCTargetDesc/RISCVMCCodeEmitter.cpp
sed -n '670,720p' $f

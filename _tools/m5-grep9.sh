#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'getCopyFromReg' $S/lib/Target/RISCV/RISCVISelLowering.cpp | head -6
grep -n 'getCopyFromReg' -B3 -A6 $S/lib/Target/RISCV/RISCVISelLowering.cpp | sed -n '1,60p'

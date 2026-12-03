#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'BRCOND' "$S/lib/Target/RISCV/RISCVISelLowering.cpp" | head -10
grep -n 'case ISD::BRCOND' -A25 "$S/lib/Target/RISCV/RISCVISelLowering.cpp" | head -40

#!/bin/bash
sed -n '316,326p' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/RISCVInstrFormats.td
echo '--- ADJCALLSTACK lines ---'
sed -n '2164,2172p' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/RISCVInstrInfo.td

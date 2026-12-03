#!/bin/bash
grep -rn '^class Pseudo\|class Pseudo<' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/*.td /home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai/*.td | head -5
echo '--- RISCV ADJCALLSTACK ---'
grep -n 'ADJCALLSTACKDOWN' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/RISCVInstrInfo.td | head -3
sed -n "$(grep -n 'ADJCALLSTACKDOWN' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/RISCVInstrInfo.td | head -1 | cut -d: -f1)p" /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/RISCVInstrInfo.td

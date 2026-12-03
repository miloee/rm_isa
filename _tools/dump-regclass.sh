#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenRegisterInfo.inc
grep -n 'RegClass' $f | head -10
echo '--- how RISCV code refers to GPRRegClass ---'
grep -rn 'GPRRegClass' /home/milo/rvv-alt/llvm-project/llvm/lib/Target/RISCV/AsmParser/RISCVAsmParser.cpp | head -5

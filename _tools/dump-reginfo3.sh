#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenRegisterInfo.inc
ls -la $f
grep -c 'RegClass' $f
grep -o 'TargetRegisterClass \*const [A-Za-z0-9_]*RegClass' $f | head -5
grep -n 'MC_DESC' $f | head

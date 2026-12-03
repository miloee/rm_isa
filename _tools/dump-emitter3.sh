#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenMCCodeEmitter.inc
grep -n 'case RISCV::ADDI:' -A10 $f | head -15

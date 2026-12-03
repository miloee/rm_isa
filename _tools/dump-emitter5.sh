#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenMCCodeEmitter.inc
sed -n '5770,5820p' $f

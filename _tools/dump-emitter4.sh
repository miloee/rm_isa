#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenMCCodeEmitter.inc
sed -n '11960,12030p' $f

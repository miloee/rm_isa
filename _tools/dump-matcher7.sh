#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenAsmMatcher.inc
sed -n '300,350p' $f

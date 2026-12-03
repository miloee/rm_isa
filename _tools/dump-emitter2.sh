#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RISCV/RISCVGenMCCodeEmitter.inc
grep -o 'get[A-Za-z0-9_]*(MI, [0-9]\+, Fixups, STI)' $f | sort -u | head -10
echo '=== sample case ==='
sed -n '9,40p' $f

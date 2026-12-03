#!/bin/bash
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/csuite-opt
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
echo '== t5 run full'; timeout 20 "$SPIKE" "$D/t5_rec.elf" --dump-regs --out-addr 0x121c4 2>&1 | tail -4; echo rc=$?
echo '== fib asm'; "$BIN/llc" -mtriple=rm -O2 "$D/t5_rec.ll" -o - 2>/dev/null | sed -n '/fib:/,/Lfunc_end/p' | head -30

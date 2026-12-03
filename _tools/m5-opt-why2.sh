#!/bin/bash
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/csuite-opt
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
echo '-- A: direct, stderr dropped'
timeout 20 "$SPIKE" "$D/t1_arith.elf" --dump-regs --out-addr 0x121c4 2>/dev/null | head -3
echo '-- B: capture'
out=$(timeout 20 "$SPIKE" "$D/t1_arith.elf" --dump-regs --out-addr 0x121c4 2>/dev/null | grep -o 'r21=0x[0-9a-f]*' | head -1)
echo "out=[$out]"
echo '-- C: full stderr'
timeout 20 "$SPIKE" "$D/t1_arith.elf" --dump-regs --out-addr 0x121c4 2>&1 | tail -3

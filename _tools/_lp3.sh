#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/lp-dyn2
mkdir -p "$D/log"
echo "files:"; ls -la "$D"/*.elf "$D"/linpack.ll 2>/dev/null | head
echo "--- RM stats:"
timeout 120 $ROOT/RM-Tools/sim/rmsim --elf "$D/linpack.rm.elf" --syscall --stats 2>&1 >/dev/null | grep -o "steps=[0-9]*.*jumps=[0-9]*" || echo "RM FAILED"
echo "--- RV run (no log, 60s):"
timeout 60 /home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike --isa=rv64gc "$D/linpack.rv.elf" >/dev/null 2>&1; echo "spike rc=$?"

#!/bin/bash
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/rvbench
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
timeout 30 "$SPIKE" --isa=rv64gc --log-commits --log=/tmp/rv2.log "$D/dhrystone.elf" >/tmp/rv2.out 2>/tmp/rv2.err; echo rc=$?
wc -l /tmp/rv2.log 2>/dev/null; tail -3 /tmp/rv2.err; head -3 /tmp/rv2.log 2>/dev/null

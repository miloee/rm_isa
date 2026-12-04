#!/bin/bash
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/rvbench
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
timeout 300 "$SPIKE" --isa=rv64gc "$D/dhrystone.elf" > /tmp/rvd.out 2>/tmp/rvd.err; echo "dhry rc=$?"
tail -3 /tmp/rvd.err
timeout 300 "$SPIKE" --isa=rv64gc --log-commits --log=/tmp/rv.log "$D/dhrystone.elf" > /dev/null 2>/tmp/rvl.err; echo "log rc=$?"
wc -l /tmp/rv.log 2>/dev/null; head -5 /tmp/rv.log 2>/dev/null

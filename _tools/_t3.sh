#!/bin/bash
cd /mnt/d/dsh_workspace
RM-Tools/sim/rmsim --elf _tmp/cmpbench/dhrystone.rm.elf --trace --trace-from 0 --trace-to 200000 > /tmp/dh.trace 2>/dev/null
echo "lines: $(wc -l < /tmp/dh.trace)"
echo "head:"; head -3 /tmp/dh.trace
echo "csel: $(grep -c csel /tmp/dh.trace || true)"
echo "beq/bne/blt/bge/bt: $(grep -cE '(^|[[:space:]])(beq|bne|blt|bge|bltu|bgeu|bt)x?[[:space:]]' /tmp/dh.trace || true)"
echo "jal/jalr: $(grep -cE '(^|[[:space:]])(jal|jalr)[[:space:]]' /tmp/dh.trace || true)"

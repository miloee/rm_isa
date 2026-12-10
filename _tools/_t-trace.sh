#!/bin/bash
cd /mnt/d/dsh_workspace
SIM=RM-Tools/sim/rmsim
D=_tmp/cmpbench
$SIM --elf $D/dhrystone.rm.elf --trace > /tmp/dhry.trace 2>/tmp/dhry.err
echo "trace lines: $(wc -l < /tmp/dhry.trace)"
echo "csel executions: $(grep -c csel /tmp/dhry.trace)"
echo "condbr (beq|bne|blt|bge|bt): $(grep -cE '^\s*(beq|bne|blt|bge|bltu|bgeu|bt)' /tmp/dhry.trace)"
head -2 /tmp/dhry.trace

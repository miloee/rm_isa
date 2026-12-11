#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
echo "=== rmsim with stats:"
timeout 60 $RMSIM --elf $D/filterbank.elf --syscall --stats 2>&1 | head -5
echo "=== trace tail:"
timeout 60 $RMSIM --elf $D/filterbank.elf --syscall --trace --max-steps 100000 --trace-from 99980 --trace-to 100000 2>&1 | tail -8
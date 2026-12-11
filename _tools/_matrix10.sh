#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
timeout 120 $RMSIM --elf $D/matrix1.elf --syscall --max-steps 2000000 --trace --trace-from 1999990 --trace-to 2000000 2>&1 | tail -12
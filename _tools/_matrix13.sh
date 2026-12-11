#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
timeout 120 $RMSIM --elf $D/matrix1.elf --syscall --max-steps 20000 --trace --trace-from 5100 --trace-to 5300 2>&1 | sed -n '1,60p'
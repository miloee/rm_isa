#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
timeout 60 $RMSIM --elf $D/filterbank.elf --syscall --trace --max-steps 3000000 >/dev/null 2>_tmp/fb2.trace
tail -14 _tmp/fb2.trace
wc -l _tmp/fb2.trace
#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
timeout 120 $RMSIM --elf $D/filterbank.elf --syscall --trace --trace-to 200000 2>_tmp/fb.trace >/dev/null
wc -l _tmp/fb.trace
tail -3 _tmp/fb.trace
#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
lo=1000000; hi=2000000
while [ $((hi-lo)) -gt 1 ]; do
  mid=$(( (lo+hi)/2 ))
  timeout 120 $RMSIM --elf $D/filterbank.elf --syscall --max-steps $mid >/dev/null 2>_tmp/e.txt
  if [ -s _tmp/e.txt ]; then hi=$mid; else lo=$mid; fi
done
echo "fault at step ~$hi"
timeout 120 $RMSIM --elf $D/filterbank.elf --syscall --max-steps $((hi+2)) --trace --trace-from $((hi-6)) --trace-to $((hi+2)) 2>&1 | tail -12
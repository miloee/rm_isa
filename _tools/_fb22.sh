#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
for n in 500000 1000000 2000000 5000000 10000000; do
  timeout 120 $RMSIM --elf $D/filterbank.elf --syscall --max-steps $n >/dev/null 2>_tmp/e.txt
  echo "n=$n rc=$? err=$(head -1 _tmp/e.txt)"
done
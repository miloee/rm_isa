#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
for n in 1000 5000 20000 50000 100000 150000 200000 300000; do
  timeout 60 $RMSIM --elf $D/filterbank.elf --syscall --max-steps $n >/dev/null 2>_tmp/e.txt
  echo "n=$n rc=$? err=$(head -1 _tmp/e.txt)"
done
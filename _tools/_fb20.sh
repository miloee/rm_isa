#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
# 用不断增加 max-steps 找崩溃步数
for n in 1000 5000 20000 50000 100000 150000 200000; do
  out=$(timeout 60 $RMSIM --elf $D/filterbank.elf --syscall --max-steps $n 2>&1 | head -1)
  echo "n=$n -> $out"
done
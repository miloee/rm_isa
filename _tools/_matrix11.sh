#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RMSIM=RM-Tools/sim/rmsim
# 找出第一次进入 0x120d0 的步数：用一个较小的 max-steps 二分
for n in 500 2000 5000 20000 100000; do
  last=$(timeout 60 $RMSIM --elf $D/matrix1.elf --syscall --max-steps $n --trace --trace-from $((n-3)) --trace-to $n 2>&1 | tail -2 | head -1)
  echo "n=$n : $last"
done
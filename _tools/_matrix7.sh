#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
timeout 60 $RMSIM --elf $D/matrix1.elf --syscall --trace > /dev/null 2>_tmp/m1.trace
wc -l _tmp/m1.trace
tail -5 _tmp/m1.trace
echo "=== 用 objdump 看该地址附近:"
/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump -d $D/matrix1.elf 2>/dev/null | head -5
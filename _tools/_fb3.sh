#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
# 找出错误地址出现的步数
timeout 120 $RMSIM --elf $D/filterbank.elf --syscall --trace --max-steps 3000000 2>/dev/null | tail -1
echo "=== 找崩溃前最后几步:"
grep -n "bad memory" /dev/null 2>/dev/null
timeout 120 $RMSIM --elf $D/filterbank.elf --syscall --trace --trace-to 30000 2>/dev/null | wc -l
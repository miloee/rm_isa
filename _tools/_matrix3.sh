#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
echo "=== rmsim with stderr:"
timeout 120 $RMSIM --elf $D/matrix1.elf --syscall 2>&1 | head -20; echo "rc=$?"
echo "=== rmsim 对照 md5 (passing):"
timeout 60 $RMSIM --elf $D/md5.elf --syscall 2>&1 | head -5; echo "rc=$?"
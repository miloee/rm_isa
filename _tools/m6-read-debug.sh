#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6read
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
echo '== rmsim dump =='
timeout 30 "$RMSIM" --image "$D/echo.bin" --entry 0 --syscall --dump-regs < "$D/in.txt" 2>&1 | tail -4
echo '== spike-rm trace tail =='
timeout 10 "$SPIKE" --image "$D/echo.bin" --entry 0 --syscall --trace --trace-from 1 --trace-to 80 < "$D/in.txt" 2>&1 | tail -20

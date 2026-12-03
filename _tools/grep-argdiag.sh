#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/m6grep
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
echo '-- one arg'; timeout 30 "$SPIKE" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt" 2>&1 | tail -2; echo rc=$?
echo '-- two args'; timeout 30 "$SPIKE" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt the" 2>&1 | tail -2; echo rc=$?
echo '-- two args trace'; timeout 30 "$SPIKE" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt the" --trace --trace-to 40 2>&1 | tail -6

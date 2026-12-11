#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=RM-Tools/sim/rmsim
echo "=== spike 300s:"
time timeout 300 $SPIKE $D/matrix1.elf --syscall > $D/m1.spike2.txt 2>/dev/null; echo "rc=$?"; cat $D/m1.spike2.txt
echo "=== rmsim:"
time timeout 300 $RMSIM --elf $D/matrix1.elf --syscall > $D/m1.rmsim2.txt 2>/dev/null; echo "rc=$?"; cat $D/m1.rmsim2.txt
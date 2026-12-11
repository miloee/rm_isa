#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
ls -l $D/matrix1.elf 2>/dev/null
echo "--- rmsim out:"; cat $D/matrix1.rmsim.txt 2>/dev/null | head -5
echo "--- spike out:"; cat $D/matrix1.spike.txt 2>/dev/null | head -5
echo "--- ref:"; cat $D/matrix1.ref.txt 2>/dev/null | head -5
echo "--- matrix1 with 180s spike:"
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
time timeout 180 $SPIKE $D/matrix1.elf --syscall 2>&1 | head -5; echo "rc=$?"
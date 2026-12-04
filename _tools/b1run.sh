#!/bin/bash
cd /mnt/d/dsh_workspace
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
ls -l _tmp/b1.elf _tmp/bstart.o 2>&1
echo '--- spike rc:'; timeout 15 $SPIKE _tmp/b1.elf --syscall --dump-regs > /tmp/b1.out 2>/tmp/b1.err; echo rc=$?
head -2 /tmp/b1.err
echo '--- rmsim rc:'; timeout 15 $RMSIM --elf _tmp/b1.elf --syscall --dump-regs >/tmp/b1r.out 2>/tmp/b1r.err; echo rc=$?
head -2 /tmp/b1r.err

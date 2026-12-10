#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
D=_tmp/cmpbench
echo "=== RM dhrystone output"
RM-Tools/sim/rmsim --elf $D/dhrystone.rm.elf 2>/dev/null | head -6
echo "=== RV dhrystone output"
timeout 120 $SPIKE --isa=rv64gc $D/dhrystone.rv.elf 2>/dev/null | head -6

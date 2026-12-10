#!/bin/bash
cd /mnt/d/dsh_workspace
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
timeout 8 $S --isa=rv64gc -l /tmp/fpt.elf 2>&1 | grep -B4 "trap_illegal" | head -12

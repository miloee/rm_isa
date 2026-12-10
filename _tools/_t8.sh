#!/bin/bash
cd /mnt/d/dsh_workspace
timeout 20 /home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike --isa=rv64gc -l _tmp/lp-dyn3/linpack.rv.elf 2>&1 | grep -B8 "trap_instruction_access_fault" | head -20

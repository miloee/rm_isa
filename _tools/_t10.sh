#!/bin/bash
cd /mnt/d/dsh_workspace
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
echo "--- isa=rv64imafdc"
timeout 30 $S --isa=rv64imafdc _tmp/lp-dyn3/linpack.rv.elf >/dev/null 2>&1; echo rc=$?
echo "--- isa=rv64gc"
timeout 30 $S --isa=rv64gc _tmp/lp-dyn3/linpack.rv.elf >/dev/null 2>&1; echo rc=$?
echo "--- isa=RV64GC (uppercase)"
timeout 30 $S --isa=RV64GC _tmp/lp-dyn3/linpack.rv.elf >/dev/null 2>&1; echo rc=$?

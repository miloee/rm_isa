#!/bin/bash
cd /mnt/d/dsh_workspace
RM-Tools/sim/rmsim --elf _tmp/brtest/t.elf --trace --trace-from 0 --trace-to 10 2>&1 | head -6
echo "--- dhrystone trace"
RM-Tools/sim/rmsim --elf _tmp/cmpbench/dhrystone.rm.elf --trace --trace-from 0 --trace-to 20 2>&1 | head -6

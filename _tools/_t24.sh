#!/bin/bash
cd /mnt/d/dsh_workspace
RM-Tools/sim/rmsim --elf _tmp/cmpbench/dhrystone.rm.elf --trace --trace-from 0 --trace-to 200000 > /tmp/dh.trace 2>/tmp/dh.err
echo "rc=$? lines=$(wc -l < /tmp/dh.trace) err=$(wc -c < /tmp/dh.err)"
head -2 /tmp/dh.trace

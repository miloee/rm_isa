#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RMSIM=RM-Tools/sim/rmsim
echo "=== rmsim --stats matrix1:"
timeout 120 $RMSIM --elf $D/matrix1.elf --syscall --stats 2>&1 | head -20; echo "rc=$?"
echo "=== matrix1 main 结构:"
ls benchmarks/taclebench/upstream/bench/kernel/matrix1/
grep -n "matrix1_main\|for *(\|LARGE|#define" benchmarks/taclebench/upstream/bench/kernel/matrix1/matrix1.c | head -20
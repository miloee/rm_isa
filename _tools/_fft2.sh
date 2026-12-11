#!/bin/bash
cd /mnt/d/dsh_workspace
sed -n '40,70p' benchmarks/scimark2/port_rm/bench_rm.c
echo "=== FFT test:"
sed -n '1,40p' benchmarks/scimark2/src/c/FFT.c | head -40
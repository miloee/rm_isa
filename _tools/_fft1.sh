#!/bin/bash
cd /mnt/d/dsh_workspace
grep -n "ck\|checksum" benchmarks/scimark2/port_rm/bench_rm.c | head -20
echo "=== FFT 里的转换:"
grep -nE "\(int\)|\(long\)|sqrt|sin|cos" benchmarks/scimark2/src/c/FFT.c | head -15
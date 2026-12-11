#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/scimark2-llc
grep -n "FFT_inverse" -A 15 benchmarks/scimark2/src/c/FFT.c | head -20
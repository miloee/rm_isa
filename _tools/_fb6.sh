#!/bin/bash
cd /mnt/d/dsh_workspace
K=benchmarks/taclebench/upstream/bench/kernel/filterbank
ls $K
grep -n "filterbank_core" -A 60 $K/filterbank.c | head -70
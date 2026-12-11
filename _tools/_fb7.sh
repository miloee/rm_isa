#!/bin/bash
cd /mnt/d/dsh_workspace
K=benchmarks/taclebench/upstream/bench/kernel/filterbank
sed -n '102,160p' $K/filterbank.c
#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
echo "=== filterbank:"
cat $D/filterbank.spike.txt; echo "---ref:"; cat $D/filterbank.ref.txt
echo "=== lms:"
cat $D/lms.spike.txt; echo "---ref:"; cat $D/lms.ref.txt
echo "=== 内核源码:"
sed -n '1,40p' benchmarks/taclebench/upstream/bench/kernel/lms/lms.c | head -40
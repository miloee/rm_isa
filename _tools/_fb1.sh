#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/m5-tacle-llc.sh > _tmp/tacle3.log 2>&1
grep -A5 "filterbank\] FAIL" _tmp/tacle3.log | head -8
D=_tmp/tacle-llc
echo "=== filterbank spike/rmsim/ref:"
cat $D/filterbank.spike.txt; echo "---"; cat $D/filterbank.rmsim.txt; echo "---"; cat $D/filterbank.ref.txt
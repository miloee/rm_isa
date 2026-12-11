#!/bin/bash
cd /mnt/d/dsh_workspace
grep -A6 "filterbank\] FAIL" _tmp/tacle.log | head -10
echo "==="
grep -A6 "lms\] FAIL" _tmp/tacle.log | head -10
echo "==="
grep -A6 "matrix1\] FAIL" _tmp/tacle.log | head -10
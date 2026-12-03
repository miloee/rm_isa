#!/bin/bash
cd /mnt/d/dsh_workspace
for o in O1 O3 Os; do
  CSUITE_OPT=$o timeout 300 bash _tools/m5-c-suite-opt.sh 2>&1 | grep -E 'FAIL|PASS=' | tail -4
done

#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/m5-tacle-llc.sh > _tmp/tacle.log 2>&1
grep -E "FAIL|PASS=|RESULT" _tmp/tacle.log | tail -12
#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/m5-malardalen-llc.sh > _tmp/malardalen-now.log 2>&1
echo "rc=$?"
grep -E "^\[|PASS=|FAIL=" _tmp/malardalen-now.log | tail -40
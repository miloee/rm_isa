#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/accept-all.sh --full > _tmp/accept2.log 2>&1
echo "rc=$?"
grep -E "^\s*\[FAIL|ACCEPTANCE" _tmp/accept2.log | tail -6
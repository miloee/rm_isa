#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/m5-tacle-llc.sh 2>&1 | grep -E "RESULT:|==== " | tail -3
echo "=== acceptance:"
bash _tools/accept-all.sh --full 2>&1 | tail -3
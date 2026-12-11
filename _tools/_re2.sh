#!/bin/bash
cd /mnt/d/dsh_workspace
for s in m5-tacle-llc m5-malardalen-llc; do
  echo "########## $s"
  bash _tools/$s.sh 2>&1 | grep -E "RESULT:|==== " | tail -3
done
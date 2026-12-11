#!/bin/bash
cd /mnt/d/dsh_workspace
for s in m5-malardalen-llc m5-beebs-llc m5-mbedtls-llc m5-scimark2-llc; do
  echo "########## $s"
  timeout 900 bash _tools/$s.sh 2>&1 | grep -E "RESULT:|==== " | tail -2
done
#!/bin/bash
cd /mnt/d/dsh_workspace
for s in m5-malardalen-llc m5-tacle-llc m5-beebs-llc m5-scimark2-llc m5-mbedtls-llc m5-coremark-llc m5-dhrystone-llc m5-linpack-llc; do
  printf "%-24s " "$s"
  timeout 900 bash _tools/$s.sh 2>&1 | grep -E "^RESULT:|^==== " | tail -1
done
#!/bin/bash
cd /mnt/d/dsh_workspace
for s in m5-tacle-llc m5-scimark2-llc m5-wcet-llc; do
  echo "########## $s"
  timeout 600 bash _tools/$s.sh 2>&1 | tail -8
done
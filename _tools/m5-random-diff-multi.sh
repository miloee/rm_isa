#!/bin/bash
cd /mnt/d/dsh_workspace
for s in 1 2 3 4; do
  timeout 200 python3 _tools/m5-random-diff.py 20 "$s" 2>&1 | tail -1
done

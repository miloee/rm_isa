#!/bin/bash
cd /mnt/d/dsh_workspace
for s in 777 888 999 20261204; do
  timeout 240 python3 _tools/m5-random-diff.py 30 "$s" 2>&1 | tail -1
done

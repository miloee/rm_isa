#!/bin/bash
cd /mnt/d/dsh_workspace
git add -A
git commit -q -m "docs: Embench 15/16 and MiBench 7/7 in the embedded suite status" 2>&1|tail -2
git log --oneline -3
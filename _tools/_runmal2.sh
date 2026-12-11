#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/m5-malardalen-llc.sh > _tmp/malardalen-now2.log 2>&1
grep -E "statemate|PASS=" _tmp/malardalen-now2.log | tail -6
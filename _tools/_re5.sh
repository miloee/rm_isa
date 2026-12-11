#!/bin/bash
cd /mnt/d/dsh_workspace
echo "########## scimark2"
bash _tools/m5-scimark2-llc.sh 2>&1 | grep -E "RESULT|fft" | tail -3
echo "########## acceptance"
bash _tools/accept-all.sh --full 2>&1 | tail -2
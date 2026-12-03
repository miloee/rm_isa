#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
echo '-- rmsim'; ( cd RM-Tools/sim && g++ -O2 -std=c++17 -Wall -Wextra -o rmsim sim.cpp ) 2>&1 | grep -E 'error|warning' | head -5; echo rmsim_rc=$?
echo '-- spike-rm'; bash _tools/spike-rm/build-rm-spike.sh 2>&1 | tail -3

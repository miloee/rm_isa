#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
RMSIM=RM-Tools/sim/rmsim
$RMSIM --elf _tmp/cmpbench/dhrystone.rm.elf --trace >/dev/null 2>/tmp/dhry.rm.log
wc -l /tmp/dhry.rm.log
python3 _tools/rm-pc-hist.py _tmp/cmpbench/dhrystone.rm.elf /tmp/dhry.rm.log

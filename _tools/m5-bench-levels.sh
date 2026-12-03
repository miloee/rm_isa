#!/bin/bash
# M5：基准在多个优化级别下的结果一致性（CoreMark CRC / LINPACK norm）
set -uo pipefail
cd /mnt/d/dsh_workspace
for o in O0 O1 O2 O3; do
  echo "== CoreMark $o"
  CM_LEVELS=$o timeout 300 bash _tools/m5-coremark-llc.sh 2>&1 | grep -E 'RESULT:|seedcrc|crcstate' | tail -3
done
for o in O0 O1 O2 O3; do
  echo "== LINPACK $o"
  LP_OPT=$o timeout 200 bash _tools/m5-linpack-llc.sh 2>&1 | grep -E 'RESULT:|check:' | tail -2
done

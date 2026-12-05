#!/bin/bash
# RM 动态剖析：rmsim --trace -> _tmp/cmpbench/log/<bench>.rm.tr.log，再跑各分析脚本。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cmpbench
B=${1:-coremark}
STEPS=${2:-1300000}
mkdir -p "$D/log"
"$ROOT/RM-Tools/sim/rmsim" --elf "$D/$B.rm.elf" --trace --trace-from 0 \
  --trace-to "$STEPS" --max-steps "$STEPS" >/dev/null 2>"$D/log/$B.rm.tr.log"
wc -l "$D/log/$B.rm.tr.log"

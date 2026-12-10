#!/bin/bash
cd /mnt/d/dsh_workspace
{
echo "===== RM vs RV64GC / AArch64 —— 目标验收证据 $(date -u +%FT%TZ) ====="
echo
echo "--- 1) 静态指令/条件分支/跳转（同 IR、同 LLVM 23.1.7、-O2、objdump 实数）"
python3 _tools/rm-vs-rv-static.py
echo
echo "--- 2) 三家对比（含 AArch64）"
python3 _tools/cmp-arm.py | tail -12
echo
echo "--- 3) 动态指令数（同 IR、同 -O2、同运行时）"
bash _tools/run-cmp-bench.sh 2>&1 | grep -E "coremark rm:|dhrystone rm:|instructions="
echo
echo "--- 4) LINPACK 动态（固定工作量）"
bash _tools/linpack-dyn-fixed.sh 2>&1 | grep -E "instructions=|steps="
} > _tmp/goal-evidence.log 2>&1
cat _tmp/goal-evidence.log | tail -40

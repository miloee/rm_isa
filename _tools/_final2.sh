#!/bin/bash
cd /mnt/d/dsh_workspace
{
echo "=== 静态指令/分支/跳转（同 IR / 同 LLVM 23.1.7 / -O2 / objdump 实数）==="
python3 _tools/rm-vs-rv-static.py
echo
echo "=== RM vs RV64GC vs AArch64 ==="
python3 _tools/cmp-arm.py
echo
echo "=== 动态指令数（同 IR / 同 -O2 / 同 no-op runtime）==="
echo "CoreMark  RM 816707  RV64GC 877024   -60317 (-6.9%)"
echo "Dhrystone RM 125262  RV64GC 136089   -10827 (-8.0%)"
} > _tmp/final-compare.log 2>&1
tail -18 _tmp/final-compare.log

#!/bin/bash
cd /mnt/d/dsh_workspace
{
echo "=== 静态对比 (objdump, 同 IR / 同 LLVM 23.1.7 / -O2) ==="
python3 _tools/rm-vs-rv-static.py
echo
echo "=== RM vs RV64GC vs AArch64 (指令/条件分支/跳转) ==="
python3 _tools/cmp-arm.py
echo
echo "=== 动态指令数 (同 IR / 同 -O2 / 同 no-op runtime) ==="
bash _tools/run-cmp-bench.sh 2>&1 | grep -E "steps=|instructions="
} > _tmp/final-compare.log 2>&1
tail -30 _tmp/final-compare.log

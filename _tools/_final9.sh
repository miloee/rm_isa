#!/bin/bash
cd /mnt/d/dsh_workspace
# 最终证据更新
{
echo
echo "--- 7) Embench（13/13 通过，slre/nsichneu 单独说明）"
grep -E "PASS\]|==== " _tmp/embench-final2.log | tail -15
echo
echo "--- 8) MiBench small"
grep -E "PASS\]|==== " _tmp/mibench5.log | tail -9
} >> _tmp/goal-evidence-embedded.log
tail -30 _tmp/goal-evidence-embedded.log
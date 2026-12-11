#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
echo "=== lms IR 中 fmuladd 数量:"
grep -c "llvm.fmuladd" $D/lms-nc.ll 2>/dev/null
grep -c "llvm.fmuladd" $D/lms-lms.ll 2>/dev/null
echo "=== 关键累加循环:"
grep -n "lms_output" $D/lms-nc.ll | head -5
echo "=== native 与 RM 的 sum 差异来源：看 lms_main 的 FP 操作:"
grep -oE "f(add|mul|sub|div|muladd|pext|ptrunc)" $D/lms-nc.ll | sort | uniq -c
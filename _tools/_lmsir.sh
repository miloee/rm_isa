#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 看 lms 的 IR 用什么 FP 操作
grep -oE "(fmuladd|select i1|fcmp|fptrunc|fpext|fneg|fabs)" _tmp/malardalen-llc/lms-lms.ll | sort | uniq -c
echo "--- f32/f64 类型分布:"
grep -oE "(float|double)" _tmp/malardalen-llc/lms-lms.ll | sort | uniq -c
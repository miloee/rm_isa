#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai
grep -n 'getTargetTransformInfo' -A3 $d/LanaiTargetMachine.cpp
ls $d | grep -i transform
cat $d/LanaiTargetTransformInfo.h 2>/dev/null | head -40
echo '=== Lanai.h ==='
cat $d/Lanai.h

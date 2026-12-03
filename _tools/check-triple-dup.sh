#!/bin/bash
cd /home/milo/rvv-alt/llvm-project
grep -n 'getDefaultFormat' llvm/lib/TargetParser/Triple.cpp
echo '--- lines 1160-1205 ---'
sed -n '1160,1205p' llvm/lib/TargetParser/Triple.cpp

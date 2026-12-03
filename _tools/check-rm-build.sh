#!/bin/bash
cd /home/milo/rvv-alt/llvm-project
echo "=== getDefaultFormat head ==="
sed -n '/static Triple::ObjectFormatType getDefaultFormat/,/switch/p' llvm/lib/TargetParser/Triple.cpp | head -8
sed -n '1186,1202p' llvm/lib/TargetParser/Triple.cpp
echo "=== TargetDataLayout switch ==="
sed -n '540,600p' llvm/lib/TargetParser/TargetDataLayout.cpp
echo "=== build processes ==="
ps aux | grep -E 'make|cc1plus' | grep -v grep | head -5
echo "=== build-rm artifacts ==="
ls /home/milo/rvv-alt/llvm-project/build-rm/lib 2>/dev/null | head -5
ls /home/milo/rvv-alt/llvm-project/build-rm/bin 2>/dev/null | head -5

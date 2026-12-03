#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
sed -n '1160,1230p' CMakeLists.txt
echo '=== AllTargets libs ==='
grep -rn 'AllTargetsAsmParsers\|AllTargetsDisassemblers' ../llvm/CMakeLists.txt cmake/modules/*.cmake tools/llvm-mc/CMakeLists.txt | head -10

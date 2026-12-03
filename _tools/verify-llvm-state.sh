#!/bin/bash
cd /home/milo/rvv-alt/llvm-project
echo "=== source mods ==="
git status --short llvm/include/llvm/TargetParser/Triple.h llvm/lib/TargetParser/Triple.cpp llvm/lib/TargetParser/TargetDataLayout.cpp
echo "=== rm case count ==="
grep -c 'Triple::rm\|case rm' llvm/lib/TargetParser/Triple.cpp
echo "=== build-rm llvm-mc ==="
ls -la build-rm/bin/llvm-mc 2>/dev/null | awk '{print $5, $9}'
echo "=== RM-mc generated files ==="
ls -la /mnt/d/dsh_workspace/llvm-target/RM-mc/ 2>/dev/null | head -12
echo "=== rm registered in build? ==="
grep -E 'LLVM_TARGETS_TO_BUILD|LLVM_ENABLE_PROJECTS' build-rm/CMakeCache.txt | head -3

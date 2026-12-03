#!/bin/bash
set -e
cd /home/milo/rvv-alt/llvm-project
mkdir -p /mnt/d/dsh_workspace/llvm-target/RM-mc/patches
git diff -- llvm/include/llvm/TargetParser/Triple.h llvm/lib/TargetParser/Triple.cpp llvm/lib/TargetParser/TargetDataLayout.cpp > /mnt/d/dsh_workspace/llvm-target/RM-mc/patches/llvm-rm-arch.patch
git diff -- llvm/CMakeLists.txt | head -40 > /tmp/cmake-diff.txt
wc -l /mnt/d/dsh_workspace/llvm-target/RM-mc/patches/llvm-rm-arch.patch
echo '--- cmake diff ---'
cat /tmp/cmake-diff.txt

#!/bin/bash
set -e
cd /home/milo/rvv-alt/llvm-project
git diff -- llvm/CMakeLists.txt >> /mnt/d/dsh_workspace/llvm-target/RM-mc/patches/llvm-rm-arch.patch
wc -l /mnt/d/dsh_workspace/llvm-target/RM-mc/patches/llvm-rm-arch.patch

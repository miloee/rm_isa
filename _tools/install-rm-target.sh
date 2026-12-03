#!/bin/bash
set -e
cd /home/milo/rvv-alt/llvm-project
# 1) 备份旧 RM（Lanai 派生）
if [ -d llvm/lib/Target/RM ]; then
  rm -rf /home/milo/rvv-alt/RM-lanai-old-20261203
  mv llvm/lib/Target/RM /home/milo/rvv-alt/RM-lanai-old-20261203
fi
# 2) 拷入新骨架
mkdir -p llvm/lib/Target/RM
cp -r /mnt/d/dsh_workspace/llvm-target/RM-mc/. llvm/lib/Target/RM/
rm -rf llvm/lib/Target/RM/Disassembler
echo "=== installed files ==="
find llvm/lib/Target/RM -maxdepth 2 -type f | sort
# 3) 重新配置（保留其它缓存变量）
cmake -S llvm -B build-rm -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=RM > /tmp/rm-cfg.log 2>&1 || { tail -30 /tmp/rm-cfg.log; exit 1; }
echo "CONFIG_OK"
grep -E 'LLVM_EXPERIMENTAL|LLVM_TARGETS_TO_BUILD' build-rm/CMakeCache.txt

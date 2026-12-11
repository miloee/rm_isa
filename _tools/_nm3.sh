#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
nm -n "$B" 2>&1 | head -3
echo "rc=$?"
# 也许 nm 不支持 PIE，用 readelf -s 替代
readelf -sW "$B" 2>/dev/null | head -3
#!/bin/bash
cd /mnt/d/dsh_workspace
cat _tools/linpack-dyn-fixed.sh | head -20
echo "=== 重建 linpack 的 RM/RV 对象:"
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/lp-dyn3
ls -l --time-style=+%H:%M $D/*.o 2>/dev/null | head -6
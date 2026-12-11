#!/bin/bash
cd /mnt/d/dsh_workspace
# 同一份 IR 用 RV64 后端编译，看是否同样死循环 -> 判断是基准问题还是 RM 后端问题
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
ls $D/matrix1-*.ll 2>/dev/null
echo "=== 用 RV64 编译并运行（标准 spike）："
RVSPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
ls -l $RVSPIKE 2>/dev/null | head -2
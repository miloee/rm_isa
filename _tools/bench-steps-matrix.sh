#!/bin/bash
# M5：各优化级别下 CoreMark/LINPACK 的模拟器指令步数（确定性性能指标）
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/coremark-llc
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
echo 'CoreMark (10 iter) steps by level:'
for o in O0 O1 O2 O3; do
  n=$(timeout 60 "$SPIKE" "$D/coremark_$o.elf" --syscall --max-steps 2000000000 --stats 2>&1 | grep -oE 'steps=[0-9]+' | head -1)
  echo "  $o $n"
done

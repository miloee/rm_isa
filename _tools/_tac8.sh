#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RVLD=riscv64-linux-gnu-ld
RVSPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
# 用 rv.ld 重新链接 lms 的 RV64 版
$RVLD -m elf64lriscv -T _tools/rvbench/rv.ld -o $D/lms.rv2.elf $D/start_rv.o $D/sys_rv.o $D/rt_rv.o $D/lms-lms.rv.o $D/lms-runner.rv.o 2>&1|head -3
echo "=== RV64 spike run:"
timeout 60 $RVSPIKE --isa=rv64gc $D/lms.rv2.elf 2>&1 | head -5; echo "rc=$?"
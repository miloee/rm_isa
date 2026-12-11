#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RVSPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
# 用 RV64 后端编 lms，看是否和 RM 一样返回 2147483647
$B/llc -mtriple=riscv64-unknown-elf -mattr=+m,+a,+f,+d,+c -filetype=obj $D/lms-lms.ll -o $D/lms-lms.rv.o 2>&1|head -2
$B/llc -mtriple=riscv64-unknown-elf -mattr=+m,+a,+f,+d,+c -filetype=obj $D/lms-runner.ll -o $D/lms-runner.rv.o 2>&1|head -2
RVCC=/home/milo/rvv-alt/llvm-project/build/bin/clang
$RVCC --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d -fno-builtin -ffreestanding -O2 -c /mnt/d/dsh_workspace/_tools/m5-bench-runtime.c -o $D/rt_rv.o -I/mnt/d/dsh_workspace/benchmarks/stubs 2>&1|head -2
riscv64-linux-gnu-ld -m elf64lriscv -e _start -o $D/lms.rv.elf $D/start_rv.o $D/sys_rv.o $D/rt_rv.o $D/lms-lms.rv.o $D/lms-runner.rv.o 2>&1|head -3
echo "=== RV64 spike run:"
timeout 60 $RVSPIKE --isa=rv64gc $D/lms.rv.elf 2>/dev/null; echo "rc=$?"
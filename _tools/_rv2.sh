#!/bin/bash
cd /mnt/d/dsh_workspace
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/tacle-llc
RVCC=/home/milo/rvv-alt/llvm-project/build/bin/clang
RVSPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
RVLD=/home/milo/rvv-alt/llvm-project/build/bin/ld.lld
$RVCC --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d -fno-builtin -ffreestanding -O2 -c $ROOT/_tools/m5-bench-runtime.c -o $D/rt_rv.o -I$ROOT/benchmarks/stubs 2>&1|head -3
$RVLD -m elf64lriscv -e _start -o $D/matrix1.rv.elf $D/start_rv.o $D/sys_rv.o $D/rt_rv.o $D/matrix1-matrix1.rv.o $D/matrix1-runner.rv.o 2>&1 | head -5
ls -l $D/matrix1.rv.elf 2>/dev/null
echo "=== run rv spike:"
timeout 60 $RVSPIKE --isa=rv64gc $D/matrix1.rv.elf > $D/matrix1.rv.txt 2>/dev/null; echo "rc=$?"
cat $D/matrix1.rv.txt
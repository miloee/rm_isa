#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
RVSPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
# RV64 版 start.s
printf '.text\n.globl _start\n_start:\n  li sp, 0x80000\n  call main\n  li a7, 93\n  ecall\n' > $D/start_rv.s
printf '.text\n.globl rm_write\nrm_write:\n  li a7, 64\n  ecall\n  ret\n' > $D/sys_rv.s
RVCC=/home/milo/rvv-alt/llvm-project/build/bin/clang
$RVCC --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d -c $D/start_rv.s -o $D/start_rv.o 2>&1|head -2
$RVCC --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d -c $D/sys_rv.s -o $D/sys_rv.o 2>&1|head -2
# rt 的 rv 版
$RVCC --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d -fno-builtin -ffreestanding -O2 -c $ROOT/_tools/m5-bench-runtime.c -o $D/rt_rv.o -I$ROOT/benchmarks/stubs 2>&1|head -3
ls -l $D/*_rv.o 2>/dev/null
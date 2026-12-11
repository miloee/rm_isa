#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
# 用 -ffp-contract=off 重新生成 lms IR，看返回码是否变 0
BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
K=benchmarks/taclebench/upstream/bench/kernel/lms
$CLANG $BASE -O2 -ffp-contract=off -Dmain=kmain -Ibenchmarks/stubs -I$K -o $D/lms-nc.ll $K/lms.c 2>&1|head -3
$B/llc -mtriple=rm -O2 -filetype=obj $D/lms-nc.ll -o $D/lms-nc.o 2>&1|head -3
$B/ld.lld -m elf64rm -e _start -o $D/lms-nc.elf $D/start.o $D/sys.o $D/rt.o $D/lms-nc.o $D/lms-runner.o 2>&1|head -3
echo "=== RM run (no fp contract):"
timeout 60 RM-Tools/sim/rmsim --elf $D/lms-nc.elf --syscall 2>/dev/null; echo "rc=$?"
#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
K=benchmarks/taclebench/upstream/bench/kernel/filterbank
BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
for O in O0 O1 O2; do
  $CLANG $BASE -$O -Dmain=kmain -Ibenchmarks/stubs -I$K -o $D/fb-$O.ll $K/filterbank.c 2>&1|head -2
  $B/llc -mtriple=rm -$O -filetype=obj $D/fb-$O.ll -o $D/fb-$O.o 2>&1|head -2
  $B/ld.lld -m elf64rm -e _start -o $D/fb-$O.elf $D/start.o $D/sys.o $D/rt.o $D/fb-$O.o $D/filterbank-runner.o 2>&1|head -2
  echo -n "filterbank $O: "; timeout 60 RM-Tools/sim/rmsim --elf $D/fb-$O.elf --syscall 2>&1|head -2; echo " rc=$?"
done
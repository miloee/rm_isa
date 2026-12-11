#!/bin/bash
cd /mnt/d/dsh_workspace
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/tacle-llc
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
K=$ROOT/benchmarks/taclebench/upstream/bench/kernel/lms
$CLANG $BASE -O0 -Dmain=kmain -I$ROOT/benchmarks/stubs -I$K -o $D/lms-O0.ll $K/lms.c 2>&1|head -2
for O in O0 O1 O2; do
  [ -f $D/lms-$O.ll ] || $CLANG $BASE -$O -Dmain=kmain -I$ROOT/benchmarks/stubs -I$K -o $D/lms-$O.ll $K/lms.c 2>&1|head -2
  $BIN/llc -mtriple=rm -$O -filetype=obj $D/lms-$O.ll -o $D/lms-$O.o 2>&1|head -2
  $BIN/ld.lld -m elf64rm -e _start -o $D/lms-$O.elf $D/start.o $D/sys.o $D/rt.o $D/lms-$O.o $D/lms-runner.o 2>&1|head -2
  echo -n "lms $O: "; timeout 60 RM-Tools/sim/rmsim --elf $D/lms-$O.elf --syscall 2>/dev/null; echo " rc=$?"
done
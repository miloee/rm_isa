#!/bin/bash
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
ROOT=/mnt/d/dsh_workspace
SRC=$ROOT/benchmarks/malardalen/upstream/Malardalen_Benchmark/lms/lms.c
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/malardalen-llc
for opt in -O0 -O1 -O2; do
  echo ===clang $opt===
  $CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm $opt -I$STUBS -I$SRC/.. -Dmain=kmain -o $D/lms-$opt.ll $SRC || continue
  timeout 60 $BIN/llc -mtriple=rm -O2 -filetype=obj $D/lms-$opt.ll -o /tmp/lms-$opt.o >$D/lms-$opt-llc.log 2>&1
  echo "llc rc=$?"
  head -2 $D/lms-$opt-llc.log
done

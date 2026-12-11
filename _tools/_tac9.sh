#!/bin/bash
cd /mnt/d/dsh_workspace
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/tacle-llc
CC=riscv64-linux-gnu-gcc
LD=riscv64-linux-gnu-ld
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
# RV64 参考：与 rvbench 相同做法
$CC -O2 -mcmodel=medany -ffreestanding -fno-builtin -c $ROOT/_tools/m5-bench-runtime.c -o $D/runtime.rv.o 2>&1|head -2
$CC -O2 -ffreestanding -fno-builtin -c $ROOT/_tools/rvbench/rvstub.c -o $D/rvstub.o 2>&1|head -2
$CC -mcmodel=medany -c $ROOT/_tools/rvbench/start.s -o $D/start.rv.o 2>&1|head -2
for K in lms filterbank; do
  objs="$D/start.rv.o $D/runtime.rv.o $D/rvstub.o"
  for f in $D/$K-*.ll; do
    case "$f" in *runner*) continue;; esac
    b=$(basename "$f" .ll)
    $BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$f" -o "$D/$b.rv.o" 2>&1|head -2
    objs="$objs $D/$b.rv.o"
  done
  $BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj $D/$K-runner.ll -o $D/$K-runner.rv.o 2>&1|head -2
  objs="$objs $D/$K-runner.rv.o"
  $LD -m elf64lriscv -Ttext=0x80001000 -e _start -o $D/$K.rvref.elf $objs 2>&1|head -3
  echo "=== $K RV64:"
  timeout 60 $SPIKE --isa=rv64gc $D/$K.rvref.elf 2>/dev/null; echo "rc=$?"
done
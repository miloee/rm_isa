#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
for n in b1 b2 b3 b4; do
  $CLANG -O2 -fno-builtin -S -emit-llvm _tmp/$n.c -o _tmp/$n.ll || exit 1
  $BIN/llc -mtriple=rm -O2 -filetype=obj _tmp/$n.ll -o _tmp/$n.o || { echo "$n llc FAIL"; continue; }
  $BIN/ld.lld -m elf64rm -e _start -o _tmp/$n.elf _tmp/bstart.o _tmp/$n.o || { echo "$n link FAIL"; continue; }
  rm=$(timeout 20 $SPIKE _tmp/$n.elf --dump-regs 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1)
  timeout 20 gcc -O2 -w _tmp/$n.c -o /tmp/$n.native && timeout 20 /tmp/$n.native; nat=$?
  echo "$n  rm=$rm  native_rc=$nat"
done

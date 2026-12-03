#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/csuite-opt
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
for ol in O0 O1 O2; do
  "$CLANG" -$ol -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/RM-Compiler/tests/c/t5_rec.c -o "$D/t5_$ol.ll"
  "$BIN/llc" -mtriple=rm -$ol -filetype=obj "$D/t5_$ol.ll" -o "$D/t5_$ol.o" 2>/dev/null
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/t5_$ol.elf" "$D/start.o" "$D/t5_$ol.o" 2>/dev/null
  out=$(timeout 30 "$SPIKE" "$D/t5_$ol.elf" --dump-regs --out-addr 0x121c4 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1)
  echo "$ol: $out"
done

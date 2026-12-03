#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/csuite-opt
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/RM-Compiler/tests/c/t1_arith.c" -o "$D/x.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/x.ll" -o "$D/x.o"
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/x.elf" "$D/start.o" "$D/x.o"
echo '=== spike out:'
timeout 20 "$SPIKE" "$D/x.elf" --dump-regs --out-addr 0x121c4; echo "spike rc=$?"

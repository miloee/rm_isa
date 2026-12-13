#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
$CLANG -O2 -fno-builtin -S -emit-llvm _tmp/bits.c -o _tmp/bits.ll || exit 1
$BIN/llc -mtriple=rm -O2 -verify-machineinstrs -filetype=obj _tmp/bits.ll -o _tmp/bits.o || exit 2
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > _tmp/bstart.s
$BIN/llvm-mc -triple=rm -filetype=obj _tmp/bstart.s -o _tmp/bstart.o
$BIN/ld.lld -m elf64rm -e _start -o _tmp/bits.elf _tmp/bstart.o _tmp/bits.o || exit 3
grep -nE 'clz|ctz|cpop|fsgnj' _tmp/bits.s 2>/dev/null | head
$BIN/llc -mtriple=rm -O2 _tmp/bits.ll -o _tmp/bits.s
grep -nE 'clz|ctz|cpop|fsgnj' _tmp/bits.s | head
echo '--- sim'; timeout 60 $SPIKE _tmp/bits.elf --syscall --dump-regs 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1
timeout 60 $RMSIM --elf _tmp/bits.elf --syscall --dump-regs 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1
echo '--- native'; gcc -O2 -w _tmp/bits.c -o _tmp/bits.native && _tmp/bits.native; echo rc=$?

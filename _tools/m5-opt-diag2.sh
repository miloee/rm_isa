#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/csuite-opt
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
echo '== t1 lld'; "$BIN/ld.lld" -m elf64rm -e _start -o "$D/t1.elf" "$D/start.o" "$D/t1_arith.o" 2>&1 | head -5; echo rc=$?
echo '== t1 run'; timeout 10 "$SPIKE" "$D/t1.elf" --dump-regs --out-addr 0x121c4 2>&1 | tail -4
echo '== symbols'; "$BIN/llvm-nm" "$D/t1_arith.o" 2>/dev/null | head -10

#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/csuite
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
echo '--- IR'; head -20 $D/t15_narrowloop.ll
echo '--- spike rc/output'; timeout 30 $SPIKE $D/t15_narrowloop.elf --dump-regs --out-addr 0x121c4 > /tmp/t15.out 2>&1; echo rc=$?; tail -5 /tmp/t15.out
echo '--- asm'; /home/milo/rvv-alt/llvm-official/build-official/bin/llc -mtriple=rm -O0 $D/t15_narrowloop.ll -o - | grep -E 'main:|LBB|add|lbu|sext|zext|ret|ecall' | head -30

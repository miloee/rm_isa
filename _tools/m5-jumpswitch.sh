#!/bin/bash
# M5：跳转表（switch）验收：-O2 下生成 BR_JT/间接跳转，rmsim/spike-rm 与原生 gcc 结果一致
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/jumpswitch
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
gcc -O2 "$ROOT/RM-Compiler/tests/c/t9_switch.c" -o "$D/native"
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/RM-Compiler/tests/c/t9_switch.c" -o "$D/t9.ll"
"$BIN/llc" -mtriple=rm -O2 -verify-machineinstrs -filetype=obj "$D/t9.ll" -o "$D/t9.o"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/t9.elf" "$D/start.o" "$D/t9.o"
"$BIN/llc" -mtriple=rm -O2 "$D/t9.ll" -o "$D/t9.s"
echo '== jump table shape =='
grep -qE 'jalr r0, r[0-9]+, 0' "$D/t9.s" && grep -qE 'LJTI' "$D/t9.s" && echo 'jump table: BR_JT (lw + jalr + .LJTI) OK' || { echo 'RESULT: FAIL (no jump table)'; exit 1; }
o=$(timeout 30 "$SPIKE" "$D/t9.elf" --dump-regs --out-addr 0x121c4 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1)
hexv=${o#r21=0x}
if [ -n "$hexv" ]; then rm=$(( 16#$hexv & 0xff )); else rm=-1; fi
"$D/native"; nat=$?
echo "rm=$rm native=$nat"
if [ "$rm" = "$nat" ]; then echo 'RESULT: PASS (jump table switch matches native)'; else echo 'RESULT: FAIL'; exit 1; fi

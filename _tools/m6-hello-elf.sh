#!/bin/bash
# M6：ELF 用户态差分（rmsim --elf vs spike-rm ELF 加载）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6elf
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
"$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/hello.c" -o "$D/hello.ll" || exit 1
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/hello.ll" -o "$D/hello.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/hello.elf" "$D/crt0.o" "$D/syscalls.o" "$D/hello.o" || exit 1
o1=$(timeout 60 "$RMSIM" --elf "$D/hello.elf" --syscall --out-addr 0x121c4 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" "$D/hello.elf" --syscall --out-addr 0x121c4 2>/dev/null); r2=$?
echo "== rmsim (rc=$r1) =="; printf '%s\n' "$o1"
echo "== spike-rm (rc=$r2) =="; printf '%s\n' "$o2"
if [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ]; then echo 'RESULT: PASS (ELF userland differential identical)'; else echo 'RESULT: FAIL'; exit 1; fi

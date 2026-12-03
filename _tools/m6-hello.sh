#!/bin/bash
# M6 第一里程碑：RM 用户态 hello world（C main + 汇编 crt0/syscall wrapper -> llc/lld -> spike-rm --syscall）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
"$CLANG" -O0 -S -emit-llvm "$SRC/hello.c" -o "$D/hello.ll" || exit 1
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/hello.ll" -o "$D/hello.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/hello.elf" "$D/crt0.o" "$D/syscalls.o" "$D/hello.o" || exit 1
echo '== run (spike-rm --syscall) =='
out=$("$SPIKE" "$D/hello.elf" --syscall --out-addr 0x121c4 --dump-regs 2>&1)
rc=$?
printf '%s\n' "$out"
if printf '%s' "$out" | grep -q 'hello, RM userland!'; then echo 'RESULT: PASS (userland write syscall works)'; else echo 'RESULT: FAIL'; exit 1; fi

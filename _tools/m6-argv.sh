#!/bin/bash
# M6：argv/envp 初始栈（rmsim 与 spike-rm 差分）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6argv
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
"$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/argv.c" -o "$D/argv.ll" || exit 1
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/argv.ll" -o "$D/argv.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/argv.elf" "$D/crt0.o" "$D/syscalls.o" "$D/argv.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/argv.elf" "$D/argv.bin" || exit 1
o1=$(timeout 60 "$RMSIM" --image "$D/argv.bin" --entry 0 --syscall --args "alpha beta" 2>/dev/null); r1=$?
echo "== rmsim (rc=$r1) =="; printf '%s\n' "$o1"
o2=$(timeout 60 "$SPIKE" --image "$D/argv.bin" --entry 0 --syscall --args "alpha beta" 2>/dev/null); r2=$?
echo "== spike-rm (rc=$r2) =="; printf '%s\n' "$o2"
if [ "$o1" = "alpha" ] && [ "$r1" = "3" ] && [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ]; then echo 'RESULT: PASS (argv stack identical on rmsim and spike-rm, argc=3)'; else echo 'RESULT: FAIL'; exit 1; fi

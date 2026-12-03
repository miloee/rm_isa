#!/bin/bash
# M6：read(63) 系统调用（stdin -> echo -> stdout），rmsim 与 spike-rm 差分
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6read
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
"$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/echo.c" -o "$D/echo.ll" || exit 1
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/echo.ll" -o "$D/echo.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls2.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/echo.elf" "$D/crt0.o" "$D/syscalls.o" "$D/echo.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/echo.elf" "$D/echo.bin" || exit 1
printf 'hello from stdin\n' > "$D/in.txt"
o1=$(timeout 60 "$RMSIM" --image "$D/echo.bin" --entry 0 --syscall < "$D/in.txt" 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" --image "$D/echo.bin" --entry 0 --syscall < "$D/in.txt" 2>/dev/null); r2=$?
echo "== rmsim (rc=$r1) =="; printf '%s\n' "$o1"
echo "== spike-rm (rc=$r2) =="; printf '%s\n' "$o2"
if [ "$o1" = "hello from stdin" ] && [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ]; then echo 'RESULT: PASS (read/echo identical on rmsim and spike-rm)'; else echo 'RESULT: FAIL'; exit 1; fi

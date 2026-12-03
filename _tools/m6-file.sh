#!/bin/bash
# M6：openat/read/close 宿主文件（fd 表），rmsim 与 spike-rm 差分
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6file
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
printf 'file content via RM userland\n' > "$D/in.txt"
"$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/file_echo.c" -o "$D/file_echo.ll" || exit 1
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/file_echo.ll" -o "$D/file_echo.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls3.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/file_echo.elf" "$D/crt0.o" "$D/syscalls.o" "$D/file_echo.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/file_echo.elf" "$D/file_echo.bin" || exit 1
o1=$(timeout 60 "$RMSIM" --image "$D/file_echo.bin" --entry 0 --syscall --args "$D/in.txt" 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" --image "$D/file_echo.bin" --entry 0 --syscall --args "$D/in.txt" 2>/dev/null); r2=$?
echo "== rmsim (rc=$r1) =="; printf '%s\n' "$o1"
echo "== spike-rm (rc=$r2) =="; printf '%s\n' "$o2"
if [ "$o1" = "file content via RM userland" ] && [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ]; then echo 'RESULT: PASS (openat/read/close host file identical on both simulators)'; else echo 'RESULT: FAIL'; exit 1; fi

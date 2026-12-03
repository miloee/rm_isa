#!/bin/bash
# M6 第二里程碑：libc-lite（puts/print_int/print_hex/malloc/brk）在 rmsim 与 spike-rm 上差分运行
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6b
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
for f in libc hello2; do
  "$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls2.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/libc.elf" "$D/crt0.o" "$D/syscalls.o" "$D/libc.o" "$D/hello2.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/libc.elf" "$D/libc.bin" || exit 1
o1=$(timeout 120 "$RMSIM" --image "$D/libc.bin" --entry 0 --syscall --max-steps 1000000 2>&1); r1=$?
o2=$(timeout 120 "$SPIKE" --image "$D/libc.bin" --entry 0 --syscall --max-steps 1000000 2>&1); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"
if [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ]; then echo 'RESULT: PASS (libc-lite differential identical)'; else echo 'RESULT: FAIL'; exit 1; fi

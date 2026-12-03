#!/bin/bash
# M6：hello world 在 rmsim 与 spike-rm 上的差分（平面镜像）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
"$CLANG" -O0 -S -emit-llvm "$SRC/hello.c" -o "$D/hello.ll" || exit 1
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/hello.ll" -o "$D/hello.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/hello0.elf" "$D/crt0.o" "$D/syscalls.o" "$D/hello.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/hello0.elf" "$D/hello.bin" || exit 1
echo '== rmsim =='
o1=$("$RMSIM" --image "$D/hello.bin" --entry 0 --syscall --max-steps 100000 2>&1); r1=$?
printf '%s\n' "$o1"
echo '== spike-rm =='
o2=$("$SPIKE" --image "$D/hello.bin" --entry 0 --syscall --max-steps 100000 2>&1); r2=$?
printf '%s\n' "$o2"
echo "exit rmsim=$r1 spike=$r2"
if printf '%s' "$o1" | grep -q 'hello, RM userland!' && printf '%s' "$o2" | grep -q 'hello, RM userland!' && [ "$r1" = "$r2" ]; then echo 'RESULT: PASS (rmsim/spike-rm userland differential)'; else echo 'RESULT: FAIL'; exit 1; fi

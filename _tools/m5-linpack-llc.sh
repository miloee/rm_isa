#!/bin/bash
# M5：LINPACK 经 llc -O2 编译，spike-rm 与 rmsim 输出一致，check 行数值正确
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
P=$ROOT/benchmarks/linpack/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/linpack-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
"$CLANG" $BASE -${LP_OPT:-O2} -isystem "$STUBS" -I"$P" -o "$D/linpack.ll" "$P/linpack_rm.c" || { echo 'RESULT: FAIL (clang linpack)'; exit 1; }
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

"$BIN/llc" -mtriple=rm -${LP_OPT:-O2} -filetype=obj "$D/linpack.ll" -o "$D/linpack.o" || { echo 'RESULT: FAIL (llc linpack)'; exit 1; }
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc runtime)'; exit 1; }
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/linpack.elf" "$D/start.o" "$D/sys.o" "$D/rt.o" "$D/linpack.o" || { echo 'RESULT: FAIL (lld)'; exit 1; }

timeout 300 "$SPIKE" "$D/linpack.elf" --syscall > "$D/spike.txt" 2>/dev/null; s=$?
timeout 300 "$RMSIM" --elf "$D/linpack.elf" --syscall > "$D/rmsim.txt" 2>/dev/null; r=$?
echo "spike rc=$s bytes=$(wc -c < "$D/spike.txt")  rmsim rc=$r bytes=$(wc -c < "$D/rmsim.txt")"
grep -E 'LINPACK|check:' "$D/spike.txt" | head -4
if cmp -s "$D/spike.txt" "$D/rmsim.txt" && [ "$s" = "$r" ] && [ "$s" = "0" ] &&
   grep -q 'LINPACK benchmark' "$D/spike.txt" &&
   grep -q 'check: info=0 norm=1.945618' "$D/spike.txt"; then
  echo 'RESULT: PASS (LINPACK via llc -O2: spike-rm == rmsim, norm=1.945618)'
else
  echo 'RESULT: FAIL'; grep -m2 'check:' "$D/spike.txt"; exit 1
fi

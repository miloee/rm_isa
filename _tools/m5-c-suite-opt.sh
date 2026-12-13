#!/bin/bash
# M5：C 差分套件在指定优化级别（默认 -O2，可用 CSUITE_OPT=O1/O3/Os）下编译并跑 spike-rm，与原生 gcc 结果对比
set -uo pipefail
OPT=${CSUITE_OPT:-O2}
# llc 只接受 -O0/-O1/-O2/-O3；-Os 用 -O2 生成（规模优化由 clang IR 决定）
LLCOPT=$OPT
if [ "${OPT#Os}" != "$OPT" ]; then LLCOPT=O2; fi
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/csuite-opt
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
pass=0; fail=0
for src in "$ROOT"/RM-Compiler/tests/c/*.c; do
  name=$(basename "$src" .c)
  "$CLANG" -$OPT -fno-builtin -S -emit-llvm "$src" -o "$D/$name.ll" 2>/dev/null || { echo "SKIP $name (clang)"; fail=$((fail+1)); continue; }
  if ! "$BIN/llc" -mtriple=rm -$LLCOPT -verify-machineinstrs -filetype=obj "$D/$name.ll" -o "$D/$name.o" >"$D/$name.llc.log" 2>&1; then echo "FAIL $name (llc: $(grep -m1 -oE 'cannot select[^\n]*|LLVM ERROR[^\n]*' "$D/$name.llc.log" | head -1))"; fail=$((fail+1)); continue; fi
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.elf" "$D/start.o" "$D/$name.o" >/dev/null 2>&1 || { echo "FAIL $name (lld)"; fail=$((fail+1)); continue; }
  timeout 60 "$SPIKE" "$D/$name.elf" --dump-regs --out-addr 0x121c4 >"$D/$name.out" 2>&1; src_rc=$?
  out=$(grep -o 'r21=0x[0-9a-f]*' "$D/$name.out" | head -1)
  hexv=${out#r21=0x}
  if [ -n "$hexv" ]; then rm=$(( 16#$hexv & 0xff )); else rm=-1; fi
  timeout 60 "$RMSIM" --elf "$D/$name.elf" --dump-regs --out-addr 0x121c4 >"$D/$name.rmout" 2>&1
  rm2=$(grep -o 'r21=0x[0-9a-f]*' "$D/$name.rmout" | head -1)
  hex2=${rm2#r21=0x}
  if [ -n "$hex2" ]; then rm2v=$(( 16#$hex2 & 0xff )); else rm2v=-2; fi
  gcc -$OPT -w "$src" -o "$D/$name.native" 2>/dev/null; "$D/$name.native"; nat=$?
  if [ "$rm" = "$nat" ] && [ "$rm2v" = "$nat" ]; then echo "PASS $name  spike=$rm rmsim=$rm2v native=$nat"; pass=$((pass+1)); else echo "FAIL $name  spike=$rm rmsim=$rm2v native=$nat"; fail=$((fail+1)); fi
done
echo "==== C suite -$OPT: PASS=$pass FAIL=$fail ===="
[ "$fail" = "0" ]

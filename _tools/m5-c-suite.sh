#!/bin/bash
# M5 C 差分套件：clang 通用 IR -> 官方 llc RM -> ld.lld -> spike-rm，与原生 gcc 运行结果对比。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/csuite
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
  "$CLANG" -O0 -g -S -emit-llvm "$src" -o "$D/$name.ll" 2>/dev/null || { echo "SKIP $name (clang)"; fail=$((fail+1)); continue; }
  "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$name.ll" -o "$D/$name.o" >/dev/null 2>&1 || { echo "FAIL $name (llc)"; fail=$((fail+1)); continue; }
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.elf" "$D/start.o" "$D/$name.o" >/dev/null 2>&1 || { echo "FAIL $name (lld)"; fail=$((fail+1)); continue; }
  timeout 60 "$SPIKE" "$D/$name.elf" --dump-regs --out-addr 0x121c4 >"$D/$name.out" 2>&1; src_rc=$?
  out=$(grep -o 'r21=0x[0-9a-f]*' "$D/$name.out" | head -1)
  hexv=${out#r21=0x}
  if [ -n "$hexv" ]; then rm=$(( 16#$hexv & 0xff )); else rm=-1; fi
  timeout 60 "$RMSIM" --elf "$D/$name.elf" --dump-regs --out-addr 0x121c4 >"$D/$name.rmout" 2>&1
  rm2=$(grep -o 'r21=0x[0-9a-f]*' "$D/$name.rmout" | head -1)
  hex2=${rm2#r21=0x}
  if [ -n "$hex2" ]; then rm2v=$(( 16#$hex2 & 0xff )); else rm2v=-2; fi
  gcc -O0 -w "$src" -o "$D/$name.native" 2>/dev/null; "$D/$name.native"; nat=$?
  if [ "$rm" = "$nat" ] && [ "$rm2v" = "$nat" ]; then echo "PASS $name  spike=$rm rmsim=$rm2v native=$nat"; pass=$((pass+1)); else echo "FAIL $name  spike=$rm rmsim=$rm2v native=$nat"; fail=$((fail+1)); fi
done
echo "==== C suite: PASS=$pass FAIL=$fail ===="
[ "$fail" = "0" ]

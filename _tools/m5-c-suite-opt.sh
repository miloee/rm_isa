#!/bin/bash
# M5：C 差分套件在 -O2 下（llc -O2）编译并跑 spike-rm，与原生 gcc 结果对比
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/csuite-opt
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
pass=0; fail=0
for src in "$ROOT"/RM-Compiler/tests/c/*.c; do
  name=$(basename "$src" .c)
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$src" -o "$D/$name.ll" 2>/dev/null || { echo "SKIP $name (clang)"; fail=$((fail+1)); continue; }
  if ! "$BIN/llc" -mtriple=rm -O2 -verify-machineinstrs -filetype=obj "$D/$name.ll" -o "$D/$name.o" >"$D/$name.llc.log" 2>&1; then echo "FAIL $name (llc: $(grep -m1 -oE 'cannot select[^\n]*|LLVM ERROR[^\n]*' "$D/$name.llc.log" | head -1))"; fail=$((fail+1)); continue; fi
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.elf" "$D/start.o" "$D/$name.o" >/dev/null 2>&1 || { echo "FAIL $name (lld)"; fail=$((fail+1)); continue; }
  out=$(timeout 60 "$SPIKE" "$D/$name.elf" --dump-regs --out-addr 0x121c4 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1)
  hexv=${out#r21=0x}
  if [ -n "$hexv" ]; then rm=$(( 16#$hexv & 0xff )); else rm=-1; fi
  gcc -O2 -w "$src" -o "$D/$name.native" 2>/dev/null; "$D/$name.native"; nat=$?
  if [ "$rm" = "$nat" ]; then echo "PASS $name  rm=$rm native=$nat"; pass=$((pass+1)); else echo "FAIL $name  rm=$rm native=$nat"; fail=$((fail+1)); fi
done
echo "==== C suite -O2: PASS=$pass FAIL=$fail ===="
[ "$fail" = "0" ]

#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/csuite
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
for src in "$ROOT"/RM-Compiler/tests/c/*.c; do
  name=$(basename "$src" .c)
  echo "== $name"
  timeout 60 "$CLANG" -O0 -g -S -emit-llvm "$src" -o "$D/$name.ll" && echo '  clang ok' || echo '  clang TIMEOUT/ERR'
  timeout 60 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$name.ll" -o "$D/$name.o" >/dev/null 2>&1 && echo '  llc ok' || echo '  llc TIMEOUT/ERR'
  timeout 60 "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.elf" "$D/start.o" "$D/$name.o" >/dev/null 2>&1 && echo '  lld ok' || echo '  lld TIMEOUT/ERR'
  timeout 60 "$SPIKE" "$D/$name.elf" --dump-regs --out-addr 0x121c4 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1
  echo "  spike rc=$?"
done

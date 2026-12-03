#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/RM-Compiler/tests/m6/atomictool.c" -o /tmp/at2.ll
"$BIN/llc" -mtriple=rm -O2 /tmp/at2.ll -o /tmp/at2.s 2>&1 | head -3
echo '--- AMO instructions emitted:'; grep -nE 'amo(add|swap|and|or|xor|min|max)' /tmp/at2.s | head -6
echo '--- main fetch_add big region:'; grep -n 'amoadd' -B2 -A2 /tmp/at2.s | head -10
bash "$ROOT/_tools/m6-atomic.sh" 2>&1 | tail -8

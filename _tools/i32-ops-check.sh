#!/bin/bash
# i32 合法性差分测试（验收外的额外自测；不进 accept-all 计数）。
# 覆盖：有符号/无符号 加/减/乘/除/余/移位/比较、i32<->i64 符号/零扩展、
# trunc、f32<->i32 bitcast、常量比较、运行时移位量为 0。
# 流程：clang 通用 IR -> llc -mtriple=rm -> ld.lld -> spike-rm/rmsim，与原生 gcc 比对。
# 用法: bash _tools/i32-ops-check.sh
set -uo pipefail
cd /mnt/d/dsh_workspace
D=_tmp/i32ops
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
SRC=_tools/i32-ops.c
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o" || exit 1
gcc -O1 -w "$SRC" -o "$D/native" || { echo "gcc failed"; exit 1; }
"$D/native"; nat=$?
echo "native=$nat"
fail=0
for ol in O0 O2; do
  if ! "$CLANG" -$ol -fno-builtin -S -emit-llvm "$SRC" -o "$D/t.$ol.ll" 2>"$D/clang.$ol.err"; then
    echo "clang $ol FAILED"; sed -n '1,10p' "$D/clang.$ol.err"; fail=$((fail+1)); continue
  fi
  if ! "$BIN/llc" -mtriple=rm -$ol -verify-machineinstrs -filetype=obj "$D/t.$ol.ll" -o "$D/t.$ol.o" 2>"$D/llc.$ol.err"; then
    echo "llc $ol FAILED"; sed -n '1,20p' "$D/llc.$ol.err"; fail=$((fail+1)); continue
  fi
  if ! "$BIN/ld.lld" -m elf64rm -e _start -o "$D/t.$ol.elf" "$D/start.o" "$D/t.$ol.o" 2>"$D/lld.$ol.err"; then
    echo "lld $ol FAILED"; fail=$((fail+1)); continue
  fi
  out=$(timeout 120 "$SPIKE" "$D/t.$ol.elf" --dump-regs 2>&1)
  rc=$?
  hexv=$(printf '%s\n' "$out" | grep -o 'r21=0x[0-9a-f]*' | head -1)
  if [ -z "$hexv" ]; then echo "sim $ol FAILED (no r21) rc=$rc"; fail=$((fail+1)); continue; fi
  hex=$(printf '%s' "$hexv" | sed 's/^r21=0x//')
  rm=$(( 16#$hex & 0xff ))
  echo "spike-rm $ol: rm=$rm native=$nat"
  [ "$rm" = "$nat" ] || { echo "MISMATCH $ol"; fail=$((fail+1)); }
  out2=$(timeout 120 "$RMSIM" --elf "$D/t.$ol.elf" --dump-regs 2>&1)
  hexv2=$(printf '%s\n' "$out2" | grep -o 'r21=0x[0-9a-f]*' | head -1)
  if [ -n "$hexv2" ]; then
    hex2=$(printf '%s' "$hexv2" | sed 's/^r21=0x//')
    rm2=$(( 16#$hex2 & 0xff ))
    echo "rmsim $ol: rm=$rm2"
    [ "$rm2" = "$nat" ] || { echo "MISMATCH(rmsim) $ol"; fail=$((fail+1)); }
  fi
done
echo "==== i32 ops: FAIL=$fail ===="
[ "$fail" = "0" ]

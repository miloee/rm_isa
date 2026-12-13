#!/bin/bash
# M3：浮点 lowering 验收（统一寄存器模型）——FP 相关 C 测试在 -O0/-O2 下与原生结果一致
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m3fp
SRC=$ROOT/RM-Compiler/tests/c
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
pass=0; fail=0
for name in t7_fp t12_fpmath t16_fpmix; do
  gcc -O0 -w "$SRC/$name.c" -o "$D/$name.native" 2>/dev/null; "$D/$name.native"; nat=$?
  for OL in O0 O2; do
    "$CLANG" -$OL -fno-builtin -S -emit-llvm "$SRC/$name.c" -o "$D/$name.$OL.ll" 2>/dev/null || { fail=$((fail+1)); continue; }
    if ! "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$D/$name.$OL.ll" -o "$D/$name.$OL.o" 2>/dev/null; then echo "FAIL $name $OL (llc)"; fail=$((fail+1)); continue; fi
    "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$name.$OL.elf" "$D/start.o" "$D/$name.$OL.o" 2>/dev/null || { echo "FAIL $name $OL (lld)"; fail=$((fail+1)); continue; }
    out=$(timeout 60 "$SPIKE" "$D/$name.$OL.elf" --dump-regs 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1)
    hexv=${out#r21=0x}
    if [ -n "$hexv" ]; then rm=$(( 16#$hexv & 0xff )); else rm=-1; fi
    if [ "$rm" = "$nat" ]; then pass=$((pass+1)); else echo "FAIL $name $OL rm=$rm native=$nat"; fail=$((fail+1)); fi
  done
done
echo "==== M3 FP suite: PASS=$pass FAIL=$fail ===="
[ "$fail" = "0" ] && echo 'RESULT: PASS (FP lowering: double/float C tests match native at -O0 and -O2)'
[ "$fail" = "0" ]

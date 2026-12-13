#!/bin/bash
# M5：CFI / .eh_frame 验收：-funwind-tables 编译 → .eh_frame + FDE（CFA 程序）正确 → 链接/模拟器无回归
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cfi-accept
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
"$CLANG" -O1 -funwind-tables -S -emit-llvm "$ROOT/RM-Compiler/tests/c/t5_rec.c" -o "$D/t5.ll"
"$BIN/llc" -mtriple=rm -O1 -filetype=obj "$D/t5.ll" -o "$D/t5.o"
echo '== sections =='; "$BIN/llvm-readobj" --sections "$D/t5.o" | grep -E 'Name: \.(eh_frame|rela\.eh_frame)'
echo '== CIE / FDE =='; "$BIN/llvm-readobj" --unwind "$D/t5.o" > "$D/unwind.txt" 2>&1 || true
grep -qE 'return_address_register: 16' "$D/unwind.txt" && echo 'CIE: return_address_register = 16 (r16) OK' || { echo 'RESULT: FAIL (CIE RA)'; exit 1; }
grep -qE 'DW_CFA_def_cfa_register: reg18' "$D/unwind.txt" && echo 'FDE: def_cfa_register r18 OK' || { echo 'RESULT: FAIL (CFA)'; exit 1; }
grep -qE 'DW_CFA_offset: reg16' "$D/unwind.txt" && echo 'FDE: saved ra offset OK' || { echo 'RESULT: FAIL (ra offset)'; exit 1; }
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/t5.elf" "$D/start.o" "$D/t5.o" || { echo 'RESULT: FAIL (lld)'; exit 1; }
o=$(timeout 30 "$SPIKE" "$D/t5.elf" --dump-regs --out-addr 0x121c4 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1)
hexv=${o#r21=0x}
if [ -n "$hexv" ]; then rm=$(( 16#$hexv & 0xff )); else rm=-1; fi
"$D/t5.native" 2>/dev/null; true
echo "run: r21=$rm"
if [ "$rm" = "55" ]; then echo 'RESULT: PASS (eh_frame CFI emitted, linked and runs correctly)'; else echo 'RESULT: FAIL'; exit 1; fi

#!/bin/bash
# M4/M5 附加：ld.lld 的 -r 可重定位链接 / --gc-sections / -s strip，产物可运行
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/lld-extra
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
cat > "$D/a.s" <<'EOF'
    .text
    .globl f
f:
    li r21, 42
    jalr r0, r16, 0
    .section .text.dead,"ax",@progbits
    .globl g
g:
    li r21, 7
    jalr r0, r16, 0
EOF
cat > "$D/b.s" <<'EOF'
    .text
    .globl _start
_start:
    jal r16, f
    li r28, 93
    ecall
EOF
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/a.s" -o "$D/a.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/b.s" -o "$D/b.o" || exit 1
# 1) -r 可重定位链接
"$BIN/ld.lld" -m elf64rm -r -o "$D/comb.o" "$D/a.o" "$D/b.o" || { echo 'FAIL: lld -r'; exit 1; }
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/comb.elf" "$D/comb.o" || { echo 'FAIL: final link of -r output'; exit 1; }
# 2) --gc-sections
"$BIN/ld.lld" -m elf64rm -e _start --gc-sections -o "$D/gc.elf" "$D/a.o" "$D/b.o" || { echo 'FAIL: gc-sections link'; exit 1; }
# 3) strip
"$BIN/ld.lld" -m elf64rm -e _start -s -o "$D/strip.elf" "$D/a.o" "$D/b.o" || { echo 'FAIL: strip link'; exit 1; }
ok=1
if "$BIN/llvm-readobj" --sections "$D/gc.elf" | grep -q "\.text\.dead"; then echo "FAIL: gc-sections kept .text.dead"; ok=0; fi
if "$BIN/llvm-readobj" --sections "$D/strip.elf" | grep -q "\.symtab"; then echo "FAIL: -s kept .symtab"; ok=0; fi
run() {
  local elf="$1" tag="$2"
  "$SPIKE" "$elf" --syscall > /dev/null 2>&1; local s=$?
  "$RMSIM" --elf "$elf" --syscall > /dev/null 2>&1; local r=$?
  echo "$tag: spike=$s rmsim=$r"
  if [ "$s" != "42" ] || [ "$r" != "42" ]; then ok=0; fi
}
run "$D/comb.elf" "-r"
run "$D/gc.elf" "gc"
run "$D/strip.elf" "strip"
if [ "$ok" = "1" ]; then echo 'RESULT: PASS (lld -r / --gc-sections / -s, all runnable, exit 42)'; else echo 'RESULT: FAIL'; exit 1; fi

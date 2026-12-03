#!/bin/bash
# M6：C11 atomics（-O2 llc 展开为 NotAtomic 序列）双模拟器差分 + 期望输出
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6atomic
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
for f in libc atomictool; do
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls3.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/t.elf" "$D/crt0.o" "$D/syscalls.o" "$D/libc.o" "$D/atomictool.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/t.elf" "$D/t.bin" || exit 1
o1=$(timeout 60 "$RMSIM" --image "$D/t.bin" --entry 0 --syscall 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" --image "$D/t.bin" --entry 0 --syscall 2>/dev/null); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"
cat > "$D/expected.txt" <<'EOF'
counter=15
big=123
counter=99 expected=99 ok=3
stored=77
bits=4660
EOF
if [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ] && [ "$r1" = "0" ] && diff -u "$D/expected.txt" <(printf '%s\n' "$o1") > /dev/null; then
  echo 'RESULT: PASS (C11 atomics: i64 AMO + i32 NotAtomic, rmsim == spike-rm == expected)'
else
  echo 'RESULT: FAIL'; diff -u "$D/expected.txt" <(printf '%s\n' "$o1") | head -10; exit 1
fi

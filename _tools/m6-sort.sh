#!/bin/bash
# M6：qsort/strcmp/函数指针回调 + 字符串与整数排序，rmsim 与 spike-rm 差分 + 期望输出校验
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6sort
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
for f in libc sorttest; do
  "$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls2.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/sort.elf" "$D/crt0.o" "$D/syscalls.o" "$D/libc.o" "$D/sorttest.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/sort.elf" "$D/sort.bin" || exit 1
o1=$(timeout 120 "$RMSIM" --image "$D/sort.bin" --entry 0 --syscall --max-steps 2000000 2>&1); r1=$?
o2=$(timeout 120 "$SPIKE" --image "$D/sort.bin" --entry 0 --syscall --max-steps 2000000 2>&1); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"
cat > "$D/expected.txt" <<'EOF'
apple
apricot
banana
cherry
date
fig
kiwi
mango
pear
zebra
nums: 1 3 4 7 9 19 23 42 56 77 88 100
EOF
if [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ] && [ "$r1" = "0" ] && diff -u "$D/expected.txt" <(printf '%s\n' "$o1") > /dev/null; then
  echo 'RESULT: PASS (qsort/strcmp/函数指针回调：rmsim == spike-rm == expected)'
else
  echo 'RESULT: FAIL'; diff -u "$D/expected.txt" <(printf '%s\n' "$o1") | head -10; exit 1
fi

#!/bin/bash
# M6：扩展 syscall（mmap/writev/clock_gettime/getrandom/getpid/exit_group）双模拟器差分
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6sys
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
for f in libc systool; do
  "$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls4.s" -o "$D/sys.o"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o"
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/t.elf" "$D/crt0.o" "$D/sys.o" "$D/libc.o" "$D/systool.o" || { echo BUILD_FAIL; exit 1; }
"$BIN/llvm-objcopy" -O binary "$D/t.elf" "$D/t.bin"
o1=$(timeout 60 "$RMSIM" --image "$D/t.bin" --entry 0 --syscall 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" --image "$D/t.bin" --entry 0 --syscall 2>/dev/null); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"
cat > "$D/expected.txt" <<'EOF'
mmap-ok
writev-ok
ts=0,0
rnd=11 48 85 122
pid=1
EOF
if [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ] && [ "$r1" = "7" ] && diff -u "$D/expected.txt" <(printf '%s\n' "$o1") > /dev/null; then
  echo 'RESULT: PASS (mmap/writev/clock_gettime/getrandom/getpid/exit_group identical on both simulators)'
else
  echo 'RESULT: FAIL'; diff -u "$D/expected.txt" <(printf '%s\n' "$o1") | head -10; exit 1
fi

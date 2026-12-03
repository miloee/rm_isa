#!/bin/bash
# M6：真实程序 SHA-256（llc -O2），与已知测试向量比对，双模拟器一致
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6sha
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
for f in libc sha256tool; do
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || { echo "FAIL llc $f"; exit 1; }
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls3.s" -o "$D/sys.o"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o"
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/t.elf" "$D/crt0.o" "$D/sys.o" "$D/libc.o" "$D/sha256tool.o" || { echo BUILD_FAIL; exit 1; }
"$BIN/llvm-objcopy" -O binary "$D/t.elf" "$D/t.bin"
o1=$(timeout 120 "$RMSIM" --image "$D/t.bin" --entry 0 --syscall 2>/dev/null); r1=$?
o2=$(timeout 120 "$SPIKE" --image "$D/t.bin" --entry 0 --syscall 2>/dev/null); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"
cat > "$D/expected.txt" <<'EOF'
abc: ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
long: 248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1
empty: e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
EOF
if [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ] && [ "$r1" = "0" ] && diff -u "$D/expected.txt" <(printf '%s\n' "$o1") > /dev/null; then
  echo 'RESULT: PASS (SHA-256 real program: rmsim == spike-rm == known vectors)'
else
  echo 'RESULT: FAIL'; diff -u "$D/expected.txt" <(printf '%s\n' "$o1") | head -10; exit 1
fi

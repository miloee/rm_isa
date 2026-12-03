set -uo pipefail
ROOT=/mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
#!/bin/bash
D=$ROOT/_tmp/m6calc
SRC=$ROOT/RM-Compiler/tests/m6
mkdir -p "$D"
for f in libc addtool; do
  "$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls3.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/t.elf" "$D/crt0.o" "$D/syscalls.o" "$D/libc.o" "$D/addtool.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/t.elf" "$D/t.bin" || exit 1
o1=$(timeout 60 "$RMSIM" --image "$D/t.bin" --entry 0 --syscall --args "0x1f 42" 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" --image "$D/t.bin" --entry 0 --syscall --args "0x1f 42" 2>/dev/null); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"
exp='a=31 b=42 sum=73 hex=49'
if [ "$o1" = "$exp" ] && [ "$o1" = "$o2" ] && [ "$r1" = "$r2" ] && [ "$r1" = "0" ]; then
  echo 'RESULT: PASS (strtol/hex formatting: rmsim == spike-rm == expected)'
else
  echo 'RESULT: FAIL'; exit 1
fi

#!/bin/bash
# M6：错误路径（open 失败 / 缺参数 / 正常短读）双模拟器差分
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6err
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"
printf 'short\n' > "$D/ok.txt"
for f in libc errtool; do
  "$CLANG" -O0 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls3.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0_args.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/t.elf" "$D/crt0.o" "$D/syscalls.o" "$D/libc.o" "$D/errtool.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/t.elf" "$D/t.bin" || exit 1
run() {
  local args="$1"
  timeout 60 "$RMSIM" --image "$D/t.bin" --entry 0 --syscall --args "$args" > "$D/r.out" 2>/dev/null; echo $? > "$D/r.rc"
  timeout 60 "$SPIKE" --image "$D/t.bin" --entry 0 --syscall --args "$args" > "$D/s.out" 2>/dev/null; echo $? > "$D/s.rc"
  if cmp -s "$D/r.out" "$D/s.out" && [ "$(cat "$D/r.rc")" = "$(cat "$D/s.rc")" ]; then echo "OK  args=[$args] out=[$(cat "$D/r.out")] rc=$(cat "$D/r.rc")"; else echo "MISMATCH args=[$args]"; ok=0; fi
}
ok=1
run "$D/nonexistent.txt"
run ""
run "$D/ok.txt"
if [ "$ok" = "1" ]; then echo 'RESULT: PASS (error paths: open failure/missing args/short read identical on both simulators)'; else echo 'RESULT: FAIL'; exit 1; fi

#!/bin/bash
# M5：Dhrystone 经 llc -O2 编译，在 spike-rm 与 rmsim 上运行；输出/退出码一致且自检值正确
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/dhry-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

for f in dhry_pack_1 dhry_pack_2; do
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$ROOT/RM-Compiler/build/$f.ll" -o "$D/$f.o" || { echo "RESULT: FAIL (llc $f)"; exit 1; }
done
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc runtime)'; exit 1; }
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/dhry.elf" \
  "$D/start.o" "$D/sys.o" "$D/rt.o" "$D/dhry_pack_1.o" "$D/dhry_pack_2.o" || { echo 'RESULT: FAIL (lld)'; exit 1; }

timeout 300 "$SPIKE" "$D/dhry.elf" --syscall > "$D/spike.txt" 2>/dev/null; s=$?
timeout 300 "$RMSIM" --elf "$D/dhry.elf" --syscall > "$D/rmsim.txt" 2>/dev/null; r=$?
echo "spike rc=$s bytes=$(wc -c < "$D/spike.txt")  rmsim rc=$r bytes=$(wc -c < "$D/rmsim.txt")"
grep -E 'Dhrystone Benchmark|Execution starts|Int_Glob|should be:   5' "$D/spike.txt" | head -4
tail -3 "$D/spike.txt"
if cmp -s "$D/spike.txt" "$D/rmsim.txt" && [ "$s" = "$r" ] && [ "$s" = "0" ] &&
   grep -q 'Dhrystone Benchmark, Version 2.0' "$D/spike.txt" &&
   grep -q 'should be:   13' "$D/spike.txt" &&
   grep -q 'should be:   DHRYSTONE PROGRAM, 2.ND STRING' "$D/spike.txt"; then
  echo 'RESULT: PASS (Dhrystone through llc -O2, spike-rm == rmsim, self-checks ok)'
else
  echo 'RESULT: FAIL'; exit 1
fi

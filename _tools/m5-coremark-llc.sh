#!/bin/bash
# M5：CoreMark 经 llc -O2 编译（clang 通用 IR -> llc -> lld），spike-rm 与 rmsim 输出一致且 CRC 正确
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
CM=$ROOT/benchmarks/coremark
PORT=$CM/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/coremark-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm -include stddef.h'
DEFS='-DPERFORMANCE_RUN=1 -DRM_SEED1=0x8 -DRM_SEED2=0x8 -DRM_SEED3=0x8 -DTOTAL_DATA_SIZE=1200 -DITERATIONS=10 -DHAS_FLOAT=0 -DMAIN_HAS_NOARGC=1 -DCLOCKS_PER_SEC=1000000 -DMEM_METHOD=0 -DSEED_METHOD=SEED_VOLATILE'
INC="-I$PORT -I$CM -I$CM/barebones -I$STUBS -include $PORT/flags.h"

for f in core_main core_list_join core_matrix core_state core_util; do
  "$CLANG" $BASE -O2 $DEFS $INC -o "$D/$f.ll" "$CM/$f.c" || { echo "RESULT: FAIL (clang $f)"; exit 1; }
done
"$CLANG" $BASE -O2 $DEFS $INC -o "$D/portme.ll" "$PORT/portme.c" || { echo 'RESULT: FAIL (clang portme)'; exit 1; }

printf '.text\n.globl _start\n_start:\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

objs="$D/start.o $D/sys.o"
for f in core_main core_list_join core_matrix core_state core_util portme; do
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || { echo "RESULT: FAIL (llc $f)"; exit 1; }
  objs="$objs $D/$f.o"
done
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc runtime)'; exit 1; }
objs="$objs $D/rt.o"
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/coremark.elf" $objs || { echo 'RESULT: FAIL (lld)'; exit 1; }

timeout 300 "$SPIKE" "$D/coremark.elf" --syscall > "$D/spike.txt" 2>/dev/null; s=$?
timeout 300 "$RMSIM" --elf "$D/coremark.elf" --syscall > "$D/rmsim.txt" 2>/dev/null; r=$?
echo "spike rc=$s bytes=$(wc -c < "$D/spike.txt")  rmsim rc=$r bytes=$(wc -c < "$D/rmsim.txt")"
tail -12 "$D/spike.txt"
if cmp -s "$D/spike.txt" "$D/rmsim.txt" && [ "$s" = "$r" ] && [ "$s" = "0" ] &&
   grep -q 'seedcrc.*0x4eaf' "$D/spike.txt" &&
   grep -q 'crclist.*0x6a79' "$D/spike.txt" &&
   grep -q 'crcmatrix.*0x5608' "$D/spike.txt" &&
   grep -q 'crcstate.*0xe5a4' "$D/spike.txt" &&
   grep -q 'Correct operation validated' "$D/spike.txt"; then
  echo 'RESULT: PASS (CoreMark via llc -O2: spike-rm == rmsim, all CRCs validated)'
else
  echo 'RESULT: FAIL'; exit 1
fi

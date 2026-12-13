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

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

# 运行库固定用 -O2 编译（库本身不是被测对象，避免把运行库的 -O0 代码生成差异混入）
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc runtime)'; exit 1; }
LEV=${CM_LEVELS:-"O0 O2"}
FIRST=""
LAST=""
for OL in $LEV; do
  objs="$D/start.o $D/sys.o $D/rt.o"
  for f in core_main core_list_join core_matrix core_state core_util portme; do
    "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$D/$f.ll" -o "$D/$f._$OL.o" || { echo "RESULT: FAIL (llc $f $OL)"; exit 1; }
    objs="$objs $D/$f._$OL.o"
  done
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/coremark_$OL.elf" $objs || { echo "RESULT: FAIL (lld $OL)"; exit 1; }
  timeout 300 "$SPIKE" "$D/coremark_$OL.elf" --syscall > "$D/spike_$OL.txt" 2>/dev/null; s=$?
  timeout 300 "$RMSIM" --elf "$D/coremark_$OL.elf" --syscall > "$D/rmsim_$OL.txt" 2>/dev/null; r=$?
  echo "$OL: spike rc=$s bytes=$(wc -c < "$D/spike_$OL.txt")  rmsim rc=$r bytes=$(wc -c < "$D/rmsim_$OL.txt")"
  if ! cmp -s "$D/spike_$OL.txt" "$D/rmsim_$OL.txt" || [ "$s" != "0" ]; then echo "RESULT: FAIL ($OL sim mismatch)"; exit 1; fi
  if ! grep -q 'seedcrc.*0x4eaf' "$D/spike_$OL.txt" || ! grep -q 'crcstate.*0xe5a4' "$D/spike_$OL.txt" ||
     ! grep -q 'Correct operation validated' "$D/spike_$OL.txt"; then echo "RESULT: FAIL ($OL CRC)"; exit 1; fi
  if [ -z "$FIRST" ]; then FIRST="$D/spike_$OL.txt"; else
    if ! cmp -s "$FIRST" "$D/spike_$OL.txt"; then echo "RESULT: FAIL ($OL output differs from first level)"; exit 1; fi
  fi
  LAST="$D/spike_$OL.txt"
done
tail -10 "$LAST"
echo "RESULT: PASS (CoreMark via llc [$LEV]: each level matches rmsim with all CRCs validated, outputs identical across levels)"

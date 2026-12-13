#!/bin/bash
# M5：用模拟器指令步数衡量代码质量（同一程序 -O0 vs -O2），CoreMark/Dhrystone
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/bench-steps
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll" 2>/dev/null

run_dhry() {
  OL=$1
  "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$ROOT/RM-Compiler/build/dhry_pack_1.ll" -o "$D/dhry1_$OL.o"
  "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$ROOT/RM-Compiler/build/dhry_pack_2.ll" -o "$D/dhry2_$OL.o"
  "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$D/rt.ll" -o "$D/rt.o"
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/dhry_$OL.elf" "$D/start.o" "$D/sys.o" "$D/rt.o" "$D/dhry1_$OL.o" "$D/dhry2_$OL.o" 2>/dev/null
  "$SPIKE" "$D/dhry_$OL.elf" --syscall --max-steps 2000000000 --stats 2>&1 | grep -oE 'steps=[0-9]+' | head -1
}

CM=$ROOT/benchmarks/coremark
PORT=$CM/port_rm
STUBS=$ROOT/benchmarks/stubs
BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm -include stddef.h'
DEFS='-DPERFORMANCE_RUN=1 -DRM_SEED1=0x8 -DRM_SEED2=0x8 -DRM_SEED3=0x8 -DTOTAL_DATA_SIZE=1200 -DITERATIONS=10 -DHAS_FLOAT=0 -DMAIN_HAS_NOARGC=1 -DCLOCKS_PER_SEC=1000000 -DMEM_METHOD=0 -DSEED_METHOD=SEED_VOLATILE'
INC="-I$PORT -I$CM -I$CM/barebones -I$STUBS -include $PORT/flags.h"

run_cm() {
  OL=$1
  objs="$D/start.o $D/sys.o $D/rt.o"
  for f in core_main core_list_join core_matrix core_state core_util; do
    "$CLANG" $BASE -O2 $DEFS $INC -o "$D/$f.ll" "$CM/$f.c" 2>/dev/null
    "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$D/$f.ll" -o "$D/$f"_"$OL".o
    objs="$objs $D/$f"_"$OL".o
  done
  "$CLANG" $BASE -O2 $DEFS $INC -o "$D/portme.ll" "$PORT/portme.c" 2>/dev/null
  "$BIN/llc" -mtriple=rm -$OL -filetype=obj "$D/portme.ll" -o "$D/portme_$OL.o"
  objs="$objs $D/portme_$OL.o"
  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/cm_$OL.elf" $objs 2>/dev/null
  "$SPIKE" "$D/cm_$OL.elf" --syscall --max-steps 2000000000 --stats 2>&1 | grep -oE 'steps=[0-9]+' | head -1
}

echo "Dhrystone (300 runs): O0 $(run_dhry O0)  O2 $(run_dhry O2)"
echo "CoreMark (10 iter):   O0 $(run_cm O0)  O2 $(run_cm O2)"

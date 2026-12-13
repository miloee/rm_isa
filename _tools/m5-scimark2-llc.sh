#!/bin/bash
# M5：SciMark 2.0 五内核经 llc -O2 编译（clang 通用 IR -> llc -> lld），
# spike-rm 与 rmsim 输出字节一致，并与原生 gcc 参考 checksum 一致。
# 一次性驱动绕过 Stopwatch 墙钟判停；不改内核数学源码。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
SC=$ROOT/benchmarks/scimark2
SRC=$SC/src/c
PORT=$SC/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/scimark2-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -ffp-contract=off -S -emit-llvm'
INC="-I$SRC -I$PORT -I$STUBS"
KERNELS='array Random FFT SOR LU MonteCarlo SparseCompRow'

for f in $KERNELS; do
  "$CLANG" $BASE -O2 $INC -o "$D/$f.ll" "$SRC/$f.c" || { echo "RESULT: FAIL (clang $f)"; exit 1; }
done
"$CLANG" $BASE -O2 $INC -o "$D/bench.ll" "$PORT/bench_rm.c" || { echo 'RESULT: FAIL (clang bench)'; exit 1; }
"$CLANG" $BASE -O2 $INC -o "$D/math.ll" "$PORT/rm_math.c" || { echo 'RESULT: FAIL (clang math)'; exit 1; }
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

LLOBJS="$D/start.o $D/sys.o"
for f in $KERNELS bench math rt; do
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || { echo "RESULT: FAIL (llc $f)"; exit 1; }
  LLOBJS="$LLOBJS $D/$f.o"
done
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/scimark2.elf" $LLOBJS || { echo 'RESULT: FAIL (lld)'; exit 1; }

timeout 300 "$SPIKE" "$D/scimark2.elf" --syscall > "$D/spike.txt" 2>/dev/null; s=$?
timeout 300 "$RMSIM" --elf "$D/scimark2.elf" --syscall > "$D/rmsim.txt" 2>/dev/null; r=$?
echo "spike rc=$s bytes=$(wc -c < "$D/spike.txt")  rmsim rc=$r bytes=$(wc -c < "$D/rmsim.txt")"
echo '--- spike output ---'; cat "$D/spike.txt"

# 原生 gcc 参考：同一份 C + 同一 rm_math 桩，host write 包装由 native_io.c 提供
gcc -O2 -w -ffreestanding -isystem "$STUBS" -I"$SRC" -I"$PORT" \
  "$SRC/array.c" "$SRC/Random.c" "$SRC/FFT.c" "$SRC/SOR.c" "$SRC/LU.c" \
  "$SRC/MonteCarlo.c" "$SRC/SparseCompRow.c" "$PORT/bench_rm.c" \
  "$PORT/rm_math.c" "$PORT/native_io.c" "$ROOT/_tools/m5-bench-runtime.c" \
  -o "$D/scimark2.native" || { echo 'RESULT: FAIL (gcc native)'; exit 1; }
"$D/scimark2.native" > "$D/ref.txt"; rc=$?
echo "native rc=$rc"; echo '--- native output ---'; cat "$D/ref.txt"

if cmp -s "$D/spike.txt" "$D/rmsim.txt" && [ "$s" = "$r" ] && [ "$s" = "0" ] && [ "$rc" = "0" ] && \
   cmp -s "$D/spike.txt" "$D/ref.txt"; then
  echo 'RESULT: PASS (SciMark2: spike-rm == rmsim == native, five-kernel checksums match)'
else
  echo 'RESULT: FAIL'; exit 1
fi

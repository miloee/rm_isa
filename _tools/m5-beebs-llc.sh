#!/bin/bash
# M5：BEEBS/Embench 整数核经 llc -O2（clang 通用 IR -> llc rm -> lld），
# spike-rm / rmsim / 原生 gcc 三方输出字节一致、退出码 0。
# 一次性驱动绕过墙钟重复测量；不改内核数学源码。
# 可选：KERNELS="k1 k2" 只跑指定内核。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
BB=$ROOT/benchmarks/beebs
PORT=$BB/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/beebs-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
SIM_TIMEOUT=${SIM_TIMEOUT:-20}
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
INC="-I$PORT -I$STUBS"
DEFS='-DBOARD_REPEAT_FACTOR=32 -DCALIB_SCALE=0'

# DEFER：nsichneu（双模拟器空转，volatile long 状态机）、aha-mont64（llc 段错误，64-bit Montgomery 乘法寄存器类）。
ALL_KERNELS='bs bubblesort cover crc crc32 compress dijkstra duff fibcall statemate levenshtein strstr tarai lcdnum huffbench mergesort'
KERNELS=${KERNELS:-$ALL_KERNELS}

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

# 运行库与支撑文件只编一次
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$CLANG" $BASE -O2 $DEFS $INC -o "$D/board.ll" "$PORT/board.c"
"$CLANG" $BASE -O2 $DEFS $INC -o "$D/beebsc.ll" "$PORT/beebsc.c"
for o in rt board beebsc; do
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$o.ll" -o "$D/$o.o" || { echo "RESULT: FAIL (llc $o)"; exit 1; }
done

npass=0; nfail=0; failed=""
for K in $KERNELS; do
  SD=$BB/upstream/src/$K
  KSRC=$(find "$SD" -maxdepth 1 -name '*.c')
  if [ -z "$KSRC" ]; then echo "[$K] no source"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi
  OVR=$PORT/overrides/$K.sed
  KNAT=""; kll=""; ok=1
  for f in $KSRC; do
    b=$(basename "$f" .c)
    if [ -f "$OVR" ]; then
      sed -f "$OVR" "$f" > "$D/$K-$b.c"
      src="$D/$K-$b.c"
    else
      src="$f"
    fi
    KNAT="$KNAT $src"
    "$CLANG" $BASE -O2 $DEFS $INC -I"$SD" -o "$D/$K-$b.ll" "$src" || { ok=0; break; }
    kll="$kll $D/$K-$b.ll"
  done
  "$CLANG" $BASE -O2 $DEFS $INC -DKERNEL_NAME=\"$K\" -o "$D/$K-runner.ll" "$PORT/runner.c" || ok=0
  if [ "$ok" != 1 ]; then echo "[$K] FAIL clang"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi

  objs="$D/start.o $D/sys.o $D/rt.o $D/board.o $D/beebsc.o"
  for l in $kll; do
    b=$(basename "$l" .ll)
    "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$l" -o "$D/$b.o" || { ok=0; break; }
    objs="$objs $D/$b.o"
  done
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$K-runner.ll" -o "$D/$K-runner.o" || ok=0
  if [ "$ok" != 1 ]; then echo "[$K] FAIL llc"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi
  objs="$objs $D/$K-runner.o"

  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$K.elf" $objs || { echo "[$K] FAIL lld"; nfail=$((nfail+1)); failed="$failed $K"; continue; }
  timeout "$SIM_TIMEOUT" "$SPIKE" "$D/$K.elf" --syscall > "$D/$K.spike.txt" 2>/dev/null; s=$?
  timeout "$SIM_TIMEOUT" "$RMSIM" --elf "$D/$K.elf" --syscall > "$D/$K.rmsim.txt" 2>/dev/null; r=$?

  gcc -O2 -w -ffreestanding -isystem "$STUBS" -I"$PORT" -I"$SD" $DEFS \
    $KNAT "$PORT/runner.c" "$PORT/board.c" "$PORT/beebsc.c" "$PORT/native_io.c" \
    "$ROOT/_tools/m5-bench-runtime.c" -DKERNEL_NAME=\"$K\" -o "$D/$K.native" || { echo "[$K] FAIL native gcc"; nfail=$((nfail+1)); failed="$failed $K"; continue; }
  "$D/$K.native" > "$D/$K.ref.txt"; rc=$?

  if [ "$s" = "$r" ] && [ "$s" = "0" ] && [ "$rc" = "0" ] && \
     cmp -s "$D/$K.spike.txt" "$D/$K.rmsim.txt" && cmp -s "$D/$K.spike.txt" "$D/$K.ref.txt"; then
    echo "[$K] PASS $(tr '\n' ' ' < "$D/$K.spike.txt")"
    npass=$((npass+1))
  else
    echo "[$K] FAIL spike=$s rmsim=$r native=$rc"
    echo "  spike: $(cat "$D/$K.spike.txt")"
    echo "  rmsim: $(cat "$D/$K.rmsim.txt")"
    echo "  ref:   $(cat "$D/$K.ref.txt")"
    nfail=$((nfail+1)); failed="$failed $K"
  fi
done

echo "==== BEEBS: PASS=$npass FAIL=$nfail"
if [ "$nfail" = 0 ]; then echo "RESULT: PASS"; else echo "RESULT: FAIL:$failed"; exit 1; fi

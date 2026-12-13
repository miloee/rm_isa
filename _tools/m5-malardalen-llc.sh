#!/bin/bash
# Mälardalen WCET 整数/控制流核经 llc -O2（clang 通用 IR -> llc rm -> lld），
# spike-rm / rmsim / 原生 gcc 三方输出字节一致、无陷阱/死循环。
# 内核 main 以 -Dmain=kmain 重命名，runner.c 调用并打印返回值。
# 可选：KERNELS="k1 k2"；SIM_TIMEOUT 单模拟器秒数（默认 20）。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
MD=$ROOT/benchmarks/malardalen
SRC=$MD/upstream/Malardalen_Benchmark
PORT=$MD/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/malardalen-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
NATIVE_IO=$ROOT/benchmarks/embench-iot/port_rm/native_io.c
SIM_TIMEOUT=${SIM_TIMEOUT:-20}
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
INC="-I$STUBS"
DEFS='-Dmain=kmain'
CLANG_OPT=${CLANG_OPT:--O2}

EASY='cnt cover crc duff edn fac fibcall insertsort jfdctint lcdnum ludcmp minver ndes ns prime qsort-exam qurt recursion select statemate ud compress expint fir janne_complex lms sqrt bs fft1'
KERNELS=${KERNELS:-$EASY}
KEXTRA=${KEXTRA:-}
SRCS=${SRCS:-}

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo "RESULT: FAIL (llc rt)"; exit 1; }

npass=0; nfail=0; failed=""
for K in $KERNELS; do
  SD=$SRC/$K
  # per-kernel defaults (overridable by environment)
  K_SRCS=${SRCS:-}; K_KEXTRA=${KEXTRA:-}
  if [ "$K" = "sqrt" ]; then
    [ -z "$K_SRCS" ] && K_SRCS="sqrt_fabsfix.c"
    [ -z "$K_KEXTRA" ] && K_KEXTRA="$PORT/sqrt_kmain.c"
  fi
  if [ -n "$K_SRCS" ]; then KSRC=$(for f in $K_SRCS; do echo "$SD/$f"; done); else KSRC=$(find "$SD" -maxdepth 1 -name '*.c' | sort); fi
  if [ -z "$KSRC" ]; then echo "[$K] no source"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi
  kll=""; ok=1; KNAT=""
  for f in $KSRC; do
    b=$(basename "$f" .c)
    "$CLANG" $BASE $CLANG_OPT $DEFS $INC -I"$SD" -o "$D/$K-$b.ll" "$f" || { ok=0; break; }
    kll="$kll $D/$K-$b.ll"; KNAT="$KNAT $f"
  done
  for xf in $K_KEXTRA; do
    b=$(basename "$xf" .c)
    "$CLANG" $BASE $CLANG_OPT $INC -I"$SD" -o "$D/$K-$b.ll" "$xf" || { ok=0; break; }
    kll="$kll $D/$K-$b.ll"; KNAT="$KNAT $xf"
  done
  "$CLANG" $BASE $CLANG_OPT $INC -DKERNEL_NAME=\"$K\" -o "$D/$K-runner.ll" "$PORT/runner.c" || ok=0
  if [ "$ok" != 1 ]; then echo "[$K] FAIL clang"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi

  objs="$D/start.o $D/sys.o $D/rt.o"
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

  okn=1; KNATOBJ=""
  for f in $KNAT; do
    b=$(basename "$f" .c)
    gcc -O2 -w -ffreestanding -isystem "$STUBS" -I"$SD" $DEFS -c "$f" -o "$D/$K-$b.native.o" || { okn=0; break; }
    KNATOBJ="$KNATOBJ $D/$K-$b.native.o"
  done
  gcc -O2 -w -ffreestanding -isystem "$STUBS" -c "$PORT/runner.c" -DKERNEL_NAME=\"$K\" -o "$D/$K-runner.native.o" || okn=0
  if [ "$okn" != 1 ]; then echo "[$K] FAIL native gcc"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi
  gcc $KNATOBJ "$D/$K-runner.native.o" "$NATIVE_IO" \
    "$ROOT/_tools/m5-bench-runtime.c" "$STUBS/rm_math.c" -o "$D/$K.native" || { echo "[$K] FAIL native link"; nfail=$((nfail+1)); failed="$failed $K"; continue; }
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

echo "==== MALARDALEN: PASS=$npass FAIL=$nfail"
if [ "$nfail" = 0 ]; then echo "RESULT: PASS"; else echo "RESULT: FAIL:$failed"; exit 1; fi

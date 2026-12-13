#!/bin/bash
# TACLeBench kernel 类整数核经 llc -O2（clang 通用 IR -> llc rm -> lld），
# spike-rm / rmsim / 原生 gcc 三方输出字节一致、退出码 0。
# 内核 main 以 -Dmain=kmain 重命名，runner.c 调用并打印返回值（0 = 自检通过）。
# 可选：KERNELS="k1 k2"；SIM_TIMEOUT 单模拟器秒数（默认 20）。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
TC=$ROOT/benchmarks/taclebench
SRC=$TC/upstream/bench/kernel
PORT=$TC/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/tacle-llc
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

EASY='binarysearch bitonic bsort complex_updates countnegative crc fac filterbank fir2dim iir insertsort jfdctint lms ludcmp matrix1 md5 minver prime recursion st'
KERNELS=${KERNELS:-$EASY}

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo "RESULT: FAIL (llc rt)"; exit 1; }

# 先打基准修补（幂等）：TACLeBench 的 matrix1_return() 用 i <= X*Z 读越界一个元素。
# clang -O2 会把这段 UB 优化成 IR 层死循环（20: br label %20），RV64 后端同样如此，
# 所以这不是 RM 的问题——把基准的意图写清楚，三方才跑同一份有定义的代码。
for pf in "$ROOT/_tools/patches"/*.patch; do
  [ -e "$pf" ] || continue
  patch -d "$TC/upstream" -p1 --forward --silent < "$pf" || true
done
npass=0; nfail=0; failed=""
for K in $KERNELS; do
  SD=$SRC/$K
  KSRC=$(find "$SD" -maxdepth 1 -name '*.c' | sort)
  if [ -z "$KSRC" ]; then echo "[$K] no source"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi
  kll=""; ok=1; KNAT=""
  for f in $KSRC; do
    b=$(basename "$f" .c)
    "$CLANG" $BASE -O2 $DEFS $INC -I"$SD" -o "$D/$K-$b.ll" "$f" || { ok=0; break; }
    kll="$kll $D/$K-$b.ll"; KNAT="$KNAT $f"
  done
  "$CLANG" $BASE -O2 $INC -DKERNEL_NAME=\"$K\" -o "$D/$K-runner.ll" "$PORT/runner.c" || ok=0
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

  # 原生参考：内核对象先以 -Dmain=kmain 编译，runner 单独编译，避免宏改名作用到 runner。
  okn=1
  KNATOBJ=""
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

echo "==== TACLe: PASS=$npass FAIL=$nfail"
if [ "$nfail" = 0 ]; then echo "RESULT: PASS"; else echo "RESULT: FAIL:$failed"; exit 1; fi

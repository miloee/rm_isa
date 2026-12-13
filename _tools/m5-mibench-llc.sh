#!/bin/bash
# MiBench "small" 子集经 llc -O2（clang IR -> llc rm -> lld），spike-rm / rmsim /
# 原生 gcc 三方差分。驱动一次性调用内核、求 checksum（不依赖 argv/clock/文件 IO）。
# 环境变量：
#   KERNEL     内核名（输出产物前缀）
#   SRC_DIR    上游内核源码目录（含 .h）
#   SRCS       上游内核 .c 文件名（空格分隔，不含带 main 的文件）
#   PORT_DIR   本地 port_rm 驱动目录（bench_rm.c）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/mibench-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
OPT=${OPT:--O2}
EXTRA_DEFS=${EXTRA_DEFS:-}
INC="-I$STUBS -I$SRC_DIR -I$PORT_DIR"

: "${KERNEL:?KERNEL required}"
: "${SRC_DIR:?SRC_DIR required}"
: "${SRCS:?SRCS required}"
: "${PORT_DIR:?PORT_DIR required}"

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc rt)'; exit 1; }

# 可选：上游源文件自带 main 时，用 -Dmain= 重命名，避免与驱动 main 链接冲突
UP_MAIN_FLAG=""
[ -n "${UP_MAIN_RENAME:-}" ] && UP_MAIN_FLAG="-Dmain=$UP_MAIN_RENAME"
kll=""; ok=1
for f in $SRCS; do
  b=$(basename "$f" .c)
  "$CLANG" $BASE $OPT $INC $EXTRA_DEFS $UP_MAIN_FLAG -o "$D/$KERNEL-$b.ll" "$SRC_DIR/$f" || { ok=0; break; }
  kll="$kll $D/$KERNEL-$b.ll"
done
# 驱动
DRIVER_FILE="${DRIVER:-$PORT_DIR/bench_rm.c}"
"$CLANG" $BASE $OPT $INC $EXTRA_DEFS -o "$D/$KERNEL-driver.ll" "$DRIVER_FILE" || ok=0

objs="$D/start.o $D/sys.o $D/rt.o"
for l in $kll "$D/$KERNEL-driver.ll"; do
  b=$(basename "$l" .ll)
  "$BIN/llc" -mtriple=rm $OPT -filetype=obj "$l" -o "$D/$b.o" || { ok=0; break; }
  objs="$objs $D/$b.o"
done
if [ "$ok" != 1 ]; then echo "[$KERNEL] FAIL llc/clang"; exit 1; fi

"$BIN/ld.lld" -m elf64rm -e _start -o "$D/$KERNEL.elf" $objs || { echo "[$KERNEL] FAIL lld"; exit 1; }

timeout 30 "$SPIKE" "$D/$KERNEL.elf" --syscall > "$D/$KERNEL.spike.txt" 2>/dev/null; s=$?
timeout 30 "$RMSIM" --elf "$D/$KERNEL.elf" --syscall > "$D/$KERNEL.rmsim.txt" 2>/dev/null; r=$?

# 原生参考：上游源先单独编译（带 main 重命名），再与驱动/运行库链接，避免标志作用到驱动 main。
NC=""; for f in $SRCS; do
  gcc $OPT -w -ffreestanding -isystem "$STUBS" -I"$SRC_DIR" -I"$PORT_DIR" $EXTRA_DEFS \
    $UP_MAIN_FLAG -c "$SRC_DIR/$f" -o "$D/$KERNEL-$(basename "$f" .c).native.o" \
    || { echo "[$KERNEL] FAIL native gcc (compile $f)"; exit 1; }
  NC="$NC $D/$KERNEL-$(basename "$f" .c).native.o"
done
gcc $OPT -w -ffreestanding -isystem "$STUBS" -I"$SRC_DIR" -I"$PORT_DIR" $EXTRA_DEFS \
  $NC "$DRIVER_FILE" "$ROOT/_tools/m5-bench-runtime.c" \
  "$ROOT/benchmarks/beebs/port_rm/native_io.c" -o "$D/$KERNEL.native" \
  || { echo "[$KERNEL] FAIL native gcc (link)"; exit 1; }
"$D/$KERNEL.native" > "$D/$KERNEL.ref.txt"; rc=$?

if [ "$s" = "$r" ] && [ "$s" = "$rc" ] && \
   cmp -s "$D/$KERNEL.spike.txt" "$D/$KERNEL.rmsim.txt" && \
   cmp -s "$D/$KERNEL.spike.txt" "$D/$KERNEL.ref.txt"; then
  echo "[$KERNEL] PASS rc=$s out='$(tr '\n' ' ' < "$D/$KERNEL.spike.txt")'"
  echo "RESULT: PASS"
else
  echo "[$KERNEL] FAIL spike=$s rmsim=$r native=$rc"
  echo "  spike: $(cat "$D/$KERNEL.spike.txt")"
  echo "  rmsim: $(cat "$D/$KERNEL.rmsim.txt")"
  echo "  ref:   $(cat "$D/$KERNEL.ref.txt")"
  echo "RESULT: FAIL"
  exit 1
fi

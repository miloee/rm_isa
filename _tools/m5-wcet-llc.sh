#!/bin/bash
# M5：TACLe / Mälardalen WCET 程序（自带 main）经 llc -O2（clang IR -> llc rm -> lld），
# spike-rm / rmsim / 原生 gcc 退出码与输出一致。
# main 返回值经 start.s 透传到退出码（TACLe <name>_return()：0=自检正确，-1/999=不符）。
# 环境变量：SUITE_DIR（程序父目录），KERNELS（空格分隔程序名）。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/wcet-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
INC="-I$STUBS"
SUITE_DIR=${SUITE_DIR:?SUITE_DIR required}
KERNELS=${KERNELS:?KERNELS required}

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc rt)'; exit 1; }

npass=0; nfail=0; failed=""
for K in $KERNELS; do
  SD=$SUITE_DIR/$K
  KSRC=$(find "$SD" -maxdepth 1 -name '*.c')
  if [ -z "$KSRC" ]; then echo "[$K] no source"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi
  kll=""; ok=1
  for f in $KSRC; do
    b=$(basename "$f" .c)
    "$CLANG" $BASE -O2 $INC -I"$SD" -o "$D/$K-$b.ll" "$f" || { ok=0; break; }
    kll="$kll $D/$K-$b.ll"
  done
  if [ "$ok" != 1 ]; then echo "[$K] FAIL clang"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi

  objs="$D/start.o $D/sys.o $D/rt.o"
  for l in $kll; do
    b=$(basename "$l" .ll)
    "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$l" -o "$D/$b.o" || { ok=0; break; }
    objs="$objs $D/$b.o"
  done
  if [ "$ok" != 1 ]; then echo "[$K] FAIL llc"; nfail=$((nfail+1)); failed="$failed $K"; continue; fi

  "$BIN/ld.lld" -m elf64rm -e _start -o "$D/$K.elf" $objs || { echo "[$K] FAIL lld"; nfail=$((nfail+1)); failed="$failed $K"; continue; }
  timeout 30 "$SPIKE" "$D/$K.elf" --syscall > "$D/$K.spike.txt" 2>/dev/null; s=$?
  timeout 30 "$RMSIM" --elf "$D/$K.elf" --syscall > "$D/$K.rmsim.txt" 2>/dev/null; r=$?

  gcc -O2 -w -ffreestanding -isystem "$STUBS" -I"$SD" \
    $KSRC "$ROOT/_tools/m5-bench-runtime.c" "$ROOT/benchmarks/beebs/port_rm/native_io.c" \
    -o "$D/$K.native" || { echo "[$K] FAIL native gcc"; nfail=$((nfail+1)); failed="$failed $K"; continue; }
  "$D/$K.native" > "$D/$K.ref.txt"; rc=$?

  if [ "$s" = "$r" ] && [ "$s" = "$rc" ] && \
     cmp -s "$D/$K.spike.txt" "$D/$K.rmsim.txt" && cmp -s "$D/$K.spike.txt" "$D/$K.ref.txt"; then
    echo "[$K] PASS rc=$s out='$(tr '\n' ' ' < "$D/$K.spike.txt")'"
    npass=$((npass+1))
  else
    echo "[$K] FAIL spike=$s rmsim=$r native=$rc"
    echo "  spike: $(cat "$D/$K.spike.txt")"
    echo "  rmsim: $(cat "$D/$K.rmsim.txt")"
    echo "  ref:   $(cat "$D/$K.ref.txt")"
    nfail=$((nfail+1)); failed="$failed $K"
  fi
done

echo "==== WCET: PASS=$npass FAIL=$nfail"
if [ "$nfail" = 0 ]; then echo "RESULT: PASS"; else echo "RESULT: FAIL:$failed"; exit 1; fi

#!/bin/bash
# mbedTLS 纯哈希核（MD5 / SHA-256）经 llc -O2（clang IR -> llc rm -> lld），
# spike-rm / rmsim / 原生 gcc 三方差分。一次性驱动绕过上游 self-test 与计时循环。
# 裁剪范围：仅 include/ + library/ 中 md5.c、sha256.c；排除 SSL/BIGNUM/ECP/PSA/DRBG。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
MB=$ROOT/benchmarks/mbedtls
UP=$MB/upstream
PORT=$MB/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/mbedtls-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
INC="-I$STUBS -I$UP/include -I$UP/library -I$PORT"

printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o"
printf '.text\n.globl rm_write\nrm_write:\n  li r28, 64\n  ecall\n  jalr r0, r16, 0\n' > "$D/sys.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/sys.s" -o "$D/sys.o"

"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/m5-bench-runtime.c" -o "$D/rt.ll"
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.ll" -o "$D/rt.o" || { echo 'RESULT: FAIL (llc rt)'; exit 1; }

LIB_SRCS="library/md5.c library/sha256.c library/sha1.c"
PORT_SRCS="platform_stub.c bench_rm.c"
objs="$D/start.o $D/sys.o $D/rt.o"
for f in $LIB_SRCS; do
  b=$(basename "$f" .c)
  "$CLANG" $BASE -O2 $INC -o "$D/$b.ll" "$UP/$f" || { echo "RESULT: FAIL (clang $f)"; exit 1; }
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$b.ll" -o "$D/$b.o" || { echo "RESULT: FAIL (llc $b)"; exit 1; }
  objs="$objs $D/$b.o"
done
for f in $PORT_SRCS; do
  b=$(basename "$f" .c)
  "$CLANG" $BASE -O2 $INC -o "$D/$b.ll" "$PORT/$f" || { echo "RESULT: FAIL (clang $f)"; exit 1; }
  "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$b.ll" -o "$D/$b.o" || { echo "RESULT: FAIL (llc $b)"; exit 1; }
  objs="$objs $D/$b.o"
done

"$BIN/ld.lld" -m elf64rm -e _start -o "$D/mbedtls.elf" $objs || { echo 'RESULT: FAIL (lld)'; exit 1; }

timeout 30 "$SPIKE" "$D/mbedtls.elf" --syscall > "$D/spike.txt" 2>/dev/null; s=$?
timeout 30 "$RMSIM" --elf "$D/mbedtls.elf" --syscall > "$D/rmsim.txt" 2>/dev/null; r=$?

gcc -O2 -w -ffreestanding -isystem "$STUBS" -I"$UP/include" -I"$UP/library" -I"$PORT" \
  "$UP/library/md5.c" "$UP/library/sha256.c" "$UP/library/sha1.c" "$PORT/platform_stub.c" "$PORT/bench_rm.c" \
  "$ROOT/benchmarks/beebs/port_rm/native_io.c" "$ROOT/_tools/m5-bench-runtime.c" \
  -o "$D/mbedtls.native" || { echo 'RESULT: FAIL (gcc native)'; exit 1; }
"$D/mbedtls.native" > "$D/ref.txt"; rc=$?

echo "spike rc=$s  rmsim rc=$r  native rc=$rc"
echo '--- spike ---'; cat "$D/spike.txt"
echo '--- rmsim ---'; cat "$D/rmsim.txt"
echo '--- native ---'; cat "$D/ref.txt"

if [ "$s" = "$r" ] && [ "$s" = "$rc" ] && [ "$s" = "0" ] && \
   cmp -s "$D/spike.txt" "$D/rmsim.txt" && cmp -s "$D/spike.txt" "$D/ref.txt"; then
  echo 'RESULT: PASS (mbedtls MD5/SHA1/SHA256: spike-rm == rmsim == native, digests match)'
else
  echo 'RESULT: FAIL'; exit 1
fi

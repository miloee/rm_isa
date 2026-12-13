#!/bin/bash
# 无符号整型差分测试：同一份 _tools/uint-tests.c
#   clang -O0/-O2 通用 IR -> llc -mtriple=rm -> ld.lld -> spike-rm / rmsim
# 与原生 gcc 运行结果对比（32 位哈希 + 退出码）。
#
# 覆盖：u8/u16/u32 的 加/减/乘/除/余（0、1、最大值、2^31 附近，除数 0 按 C UB 跳过）、
#       6 个比较谓词 ult/ule/ugt/uge/eq/ne（u8/u16/u32）、左移/逻辑右移（运行时与
#       常量移位量，0/1/31 及 u64 的 32/63）+ 有符号右移对照、u8/u16/u32 -> u64/i64
#       零扩展、i64 -> u32/u16/u8 截断、u32 <-> float/double（fcvt.wu/fcvt.s.wu 等）、
#       i32 <-> u32 bitcast、无符号溢出内建 __builtin_{add,sub,mul}_overflow、
#       lbu/lhu/lwu 无符号加载、有/无符号混合运算（C 整型提升）。
#
# 用法: bash _tools/uint-check.sh
#   SECS="0 1 2 3" OPTS="O0" bash _tools/uint-check.sh   # 只跑部分
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
cd "$ROOT"
D=_tmp/uint
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
SRC=$ROOT/_tools/uint-tests.c
SECS=${SECS:-"0 1 2 3 4 5 6 7 8"}
OPTS=${OPTS:-"O0 O2"}
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o" || exit 1

# 从模拟器 --dump-regs 输出里取 r21 的低 32 位（r21=0 时不打印，按 0 处理）
reg32() {
  local hex
  hex=$(printf '%s\n' "$1" | grep -o 'r21=0x[0-9a-f]*' | head -1)
  hex=${hex#r21=0x}
  if [ -n "$hex" ]; then printf '%08x' "$(( 16#$hex & 0xffffffff ))"; else printf '00000000'; fi
}

pass=0; fail=0; failed=""
for sec in $SECS; do
  if ! gcc -O1 -w -DNATIVE -DUINT_SECTION=$sec "$SRC" -o "$D/native$sec" 2>"$D/native$sec.err"; then
    echo "FAIL sec$sec (native gcc)"; head -3 "$D/native$sec.err"; fail=$((fail+1)); failed="$failed s$sec/native"; continue
  fi
  nat=$("$D/native$sec"); nat_rc=$?
  nat=$(printf '%s' "$nat" | tr -d '\r\n')
  for ol in $OPTS; do
    tag="sec$sec/$ol"
    o=-$ol
    ll=$D/s$sec.$ol.ll; obj=$D/s$sec.$ol.o; elf=$D/s$sec.$ol.elf
    if ! "$CLANG" $o -fno-builtin -DUINT_SECTION=$sec -S -emit-llvm "$SRC" -o "$ll" 2>"$D/s$sec.$ol.clang.err"; then
      echo "FAIL $tag (clang)"; head -3 "$D/s$sec.$ol.clang.err"; fail=$((fail+1)); failed="$failed $tag/clang"; continue
    fi
    if ! "$BIN/llc" -mtriple=rm $o -verify-machineinstrs -filetype=obj "$ll" -o "$obj" 2>"$D/s$sec.$ol.llc.err"; then
      echo "FAIL $tag (llc)"; head -5 "$D/s$sec.$ol.llc.err"; fail=$((fail+1)); failed="$failed $tag/llc"; continue
    fi
    if ! "$BIN/ld.lld" -m elf64rm -e _start -o "$elf" "$D/start.o" "$obj" 2>"$D/s$sec.$ol.lld.err"; then
      echo "FAIL $tag (lld)"; head -3 "$D/s$sec.$ol.lld.err"; fail=$((fail+1)); failed="$failed $tag/lld"; continue
    fi
    out=$("$SPIKE" "$elf" --dump-regs 2>&1); src_rc=$?
    rmh=$(reg32 "$out")
    out2=$("$RMSIM" --elf "$elf" --dump-regs 2>&1); src2_rc=$?
    rmh2=$(reg32 "$out2")
    ok=1
    [ "$rmh" = "$nat" ] || { echo "FAIL $tag spike-rm hash=$rmh native=$nat"; ok=0; }
    [ "$rmh2" = "$nat" ] || { echo "FAIL $tag rmsim hash=$rmh2 native=$nat"; ok=0; }
    [ $(( src_rc & 0xff )) = "$nat_rc" ] || { echo "FAIL $tag spike-rm exit=$(( src_rc & 0xff )) native=$nat_rc"; ok=0; }
    [ $(( src2_rc & 0xff )) = "$nat_rc" ] || { echo "FAIL $tag rmsim exit=$(( src2_rc & 0xff )) native=$nat_rc"; ok=0; }
    if [ "$ok" = "1" ]; then
      echo "PASS $tag hash=$nat (spike-rm/rmsim, exit=$nat_rc)"
      pass=$((pass+1))
    else
      fail=$((fail+1)); failed="$failed $tag"
    fi
  done
done
echo "==== uint-check: PASS=$pass FAIL=$fail (sections=[$SECS] opts=[$OPTS]) ===="
[ -n "$failed" ] && echo "failed:$failed"
[ "$fail" = "0" ]

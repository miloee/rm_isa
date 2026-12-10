#!/bin/bash
# 零寄存器（r63）参数化聚焦测试：
#   默认 --zero-reg r63：读恒 0、写丢弃（ARM XZR/WZR 语义）；
#   --zero-reg none：退化为普通 GPR，写入值保留。
# 程序：往 r63 写 0x12345678，回读到 r21；r29 = (r21 == 0)。
#   默认模式：r21=0、r29=1；none 模式：r21=0x12345678、r29=0。
set -uo pipefail
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim

$BIN/llvm-mc -triple=rm -filetype=obj _tmp/zeroreg.s -o _tmp/zeroreg.o || exit 1
$BIN/ld.lld -m elf64rm -e _start -o _tmp/zeroreg.elf _tmp/zeroreg.o || exit 2

run() {
  local sim="$1" extra="$2"
  if [ "$sim" = spike ]; then
    timeout 15 $SPIKE _tmp/zeroreg.elf --syscall --dump-regs $extra 2>&1
  else
    timeout 15 $RMSIM --elf _tmp/zeroreg.elf --syscall --dump-regs $extra 2>&1
  fi
}

fail=0
check() {
  local label="$1" expect="$2" out="$3"
  if [ "$expect" = "zero" ]; then
    if echo "$out" | grep -q 'r21=0x'; then
      echo "FAIL $label: r21 非零: $out"; fail=1
    else
      echo "PASS $label: r21=0（r63 硬连零，写被丢弃）"
    fi
  else
    if echo "$out" | grep -q 'r21=0x12345678'; then
      echo "PASS $label: r21=0x12345678（--zero-reg=none 保留写入）"
    else
      echo "FAIL $label: 期望 r21=0x12345678，实际: $out"; fail=1
    fi
  fi
}

o1=$(run spike "")
o2=$(run spike "--zero-reg none")
o3=$(run rmsim "")
o4=$(run rmsim "--zero-reg none")
echo "--- spike default: $o1"
echo "--- spike none:    $o2"
echo "--- rmsim default: $o3"
echo "--- rmsim none:    $o4"

check "spike default" zero "$o1"
check "spike none"   val   "$o2"
check "rmsim default" zero "$o3"
check "rmsim none"   val   "$o4"

echo "ZERO-REG RESULT: fail=$fail"
exit $fail

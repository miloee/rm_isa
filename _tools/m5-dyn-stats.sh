#!/bin/bash
# M5：动态执行统计（指令数 + 分支数/条件分支/taken/跳转），来自模拟器 --stats
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/bench-steps
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
run() {
  local name="$1" elf="$2"
  local o1 o2
  o1=$(timeout 120 "$RMSIM" --elf "$elf" --syscall --max-steps 2000000000 --stats 2>&1 >/dev/null | grep 'steps=')
  o2=$(timeout 120 "$SPIKE" "$elf" --syscall --max-steps 2000000000 --stats 2>&1 >/dev/null | grep 'steps=')
  echo "$name"
  echo "  rmsim : $o1"
  echo "  spike : $o2"
}
run 'CoreMark (10 iter, -O2)' "$D/cm_O2.elf"
run 'Dhrystone (300 runs, -O2)' "$D/dhry_O2.elf"
run 'LINPACK (-O2)' "$ROOT/_tmp/linpack-llc/linpack.elf"

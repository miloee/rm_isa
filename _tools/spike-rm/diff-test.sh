#!/bin/bash
# diff-test.sh：同一平面镜像分别跑 rmsim（oracle）与 spike-rm，逐寄存器+退出码对比。
#
#   bash _tools/spike-rm/diff-test.sh <image.img> [--max-steps N]
#
# 退出码 0 = 一致；非 0 = 不一致（打印两边 dump）。
set -uo pipefail
img=${1:?usage: diff-test.sh <image.img> [--max-steps N]}
shift || true
maxsteps=200000
if [ "${1:-}" = "--max-steps" ]; then maxsteps=${2:-200000}; fi

RMSIM=${RMSIM:-/mnt/d/dsh_workspace/RM-Tools/sim/rmsim}
RSPIKE=${RSPIKE:-/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike}

out_a=$("$RMSIM" --image "$img" --max-steps "$maxsteps" --dump-regs 2>&1 >/dev/null); rc_a=$?
out_b=$("$RSPIKE" --image "$img" --max-steps "$maxsteps" --dump-regs 2>&1 >/dev/null); rc_b=$?

# 归一化：只保留 rN=0x... 与 pc=0x... 的 token（rmsim 的 r21=... 无空格分隔，spike-rm 相同）
norm() { echo "$1" | tr ' ' '\n' | grep -E '^(r[0-9]+=0x[0-9a-f]+|pc=0x[0-9a-f]+)$' | sort; }
na=$(norm "$out_a"); nb=$(norm "$out_b")

if [ "$rc_a" != "$rc_b" ]; then
  echo "FAIL $(basename "$img"): 退出码 rmsim=$rc_a spike-rm=$rc_b"
  echo "--- rmsim ---"; echo "$out_a"; echo "--- spike-rm ---"; echo "$out_b"
  exit 1
fi
if [ "$na" != "$nb" ]; then
  echo "FAIL $(basename "$img"): 寄存器不一致 (exit=$rc_a)"
  diff <(echo "$na") <(echo "$nb") | head -40
  exit 1
fi
echo "PASS $(basename "$img"): exit=$rc_a regs=$(echo "$na" | wc -l) 一致"

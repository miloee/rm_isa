#!/bin/bash
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/cmpbench
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
RMSIM=/mnt/d/dsh_workspace/RM-Tools/sim/rmsim
echo '--- RM dynamic stats'
for b in coremark dhrystone; do
  timeout 120 "$RMSIM" --elf "$D/$b.rm.elf" --syscall --max-steps 2000000000 --stats >/dev/null 2>/tmp/rm_$b.stat; echo "$b rm rc=$?"
  grep 'steps=' /tmp/rm_$b.stat
done
echo '--- RV runs + commit logs'
for b in coremark dhrystone; do
  timeout 180 "$SPIKE" --isa=rv64gc --log-commits --log=/tmp/rv_$b.log "$D/$b.rv.elf" >/dev/null 2>/tmp/rv_$b.err; echo "$b rv rc=$?"
  wc -l /tmp/rv_$b.log 2>/dev/null
done

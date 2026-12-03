#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6grep
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
echo 'D='"$D"
o1=$(timeout 60 "$RMSIM" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt the" 2>/dev/null); r1=$?
o2=$(timeout 60 "$SPIKE" --image "$D/grep.bin" --entry 0 --syscall --args "$D/in.txt the" 2>/dev/null); r2=$?
echo "r1=$r1 o1=[$o1]"
echo "r2=$r2 o2=[$o2]"

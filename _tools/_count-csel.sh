#!/bin/bash
cd /mnt/d/dsh_workspace
OD=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump
tot_csel=0; tot_mv15=0
for o in _tmp/mixobj/rm_*.o; do
  c=$($OD -d --no-show-raw-insn "$o" | grep -c $'\tcsel\b')
  m=$($OD -d --no-show-raw-insn "$o" | grep -c $'\tmv\tr15,')
  echo "$(basename $o .o): csel=$c mv_to_r15=$m"
  tot_csel=$((tot_csel+c)); tot_mv15=$((tot_mv15+m))
done
echo "TOTAL csel=$tot_csel mv_to_r15=$tot_mv15"

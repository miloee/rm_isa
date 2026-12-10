#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
D=_tmp/cmpbench
B=/home/milo/rvv-alt/llvm-official/build-official/bin
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
for th in 0 200 1000; do
  $B/llc -unroll-threshold=$th -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj RM-Compiler/build/dhry_pack_1.ll -o "$D/u1.o" || continue
  $B/llc -unroll-threshold=$th -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj RM-Compiler/build/dhry_pack_2.ll -o "$D/u2.o" || continue
  $B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o "$D/u.elf" "$D/start.rv.o" "$D/rt.rv.o" "$D/u1.o" "$D/u2.o" || { echo "link fail $th"; continue; }
  th_addr=$($B/llvm-readobj --symbols "$D/u.elf" | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
  timeout 120 $S --isa=rv64gc --log-commits --log="$D/u.log" "$D/u.elf" >/dev/null 2>&1
  r=$(python3 _tools/rv-log-count.py "--tohost=$th_addr" "$D/u.log")
  echo "RV unroll=$th  $r"
done

#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
D=_tmp/lp-dyn3
B=/home/milo/rvv-alt/llvm-official/build-official/bin
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj _tools/rvbench/start.s -o "$D/start.rv.o" || exit 1
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o "$D/linpack.rv.elf" "$D/start.rv.o" "$D/rt.rv.o" "$D/lp.rv.o" || exit 1
th=$($B/llvm-readobj --symbols "$D/linpack.rv.elf" | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
timeout 300 $S --isa=rv64gc --log-commits --log="$D/log/rv.log" "$D/linpack.rv.elf" >/dev/null 2>&1
echo "spike rc=$?"
python3 _tools/rv-log-count.py "--tohost=$th" "$D/log/rv.log"
echo "--- RM:"
RM-Tools/sim/rmsim --elf "$D/linpack.rm.elf" --stats 2>&1 >/dev/null | grep -o "steps=[0-9]*.*jumps=[0-9]*"

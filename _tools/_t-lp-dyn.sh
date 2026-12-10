#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
D=_tmp/cmp-bench
th=$($B/llvm-readobj --symbols $D/linpack.rv.elf 2>/dev/null | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
echo "tohost=$th"
timeout 300 $SPIKE --isa=rv64gc --log-commits --log=$D/log/linpack.rv.log $D/linpack.rv.elf >/dev/null 2>&1
echo "spike rc=$?"
python3 _tools/rv-log-count.py "--tohost=$th" $D/log/linpack.rv.log

#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
D=_tmp/lp-dyn3
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 -filetype=obj "$D/linpack.ll" -o "$D/lp.rv.small.o" || exit 1
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o "$D/lp.rv.small.elf" "$D/start.rv.o" "$D/rt.rv.o" "$D/lp.rv.small.o" || exit 1
timeout 60 /home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike --isa=rv64gc "$D/lp.rv.small.elf" >/dev/null 2>&1
echo "spike(small code model) rc=$?"

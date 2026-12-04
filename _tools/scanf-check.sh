#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
UP=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
D=_tmp/cmpbench
$CLANG -O2 -fno-builtin -S -emit-llvm _tmp/scanftest.c -o $D/t.ll 2>/tmp/c1.err || { cat /tmp/c1.err; exit 1; }
cp $D/t.ll $D/t.rv.ll
# 给 RV 侧补 target-abi 模块标志（与运行库一致）
sed -i 's/!llvm.module.flags = !{\(.*\)}/!llvm.module.flags = !{\1}/' $D/t.rv.ll
$BIN/llc -mtriple=rm -O2 -filetype=obj $D/t.ll -o $D/t.rm.o || exit 2
$BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj $D/t.rv.ll -o $D/t.rv.o || exit 3
$BIN/ld.lld -m elf64rm -e _start -o $D/t.rm.elf $D/start.rm.o $D/rt.rm.o $D/t.rm.o || exit 4
$BIN/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o $D/t.rv.elf $D/start.rv.o $D/rt.rv.o $D/t.rv.o || exit 5
echo -n 'rm exit: '; timeout 30 $SPIKE $D/t.rm.elf --dump-regs 2>&1 | grep -o 'r21=0x[0-9a-f]*' | head -1 || true
timeout 30 $UP --isa=rv64gc $D/t.rv.elf >/dev/null 2>&1; echo "rv exit: $?"

#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/scimark2-llc
echo "=== sin 的条件序列:"
$B/llc -mtriple=rm -O2 _tmp/sintest/m.ll -o - 2>/dev/null | sed -n '/^sin:/,/Lfunc_end/p' | grep -nE "flt\.|fle\.|csel|r15"
echo "=== 重新跑 sin 比对:"
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/sintest/m.ll -o _tmp/sintest/m.o 2>&1|head -2
$B/ld.lld -m elf64rm -e _start -o _tmp/sintest/t.elf $D/start.o $D/sys.o $D/rt.o _tmp/sintest/t.o _tmp/sintest/m.o 2>&1|head -3
timeout 30 RM-Tools/sim/rmsim --elf _tmp/sintest/t.elf --syscall 2>&1|head -8
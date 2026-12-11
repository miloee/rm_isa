#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/lp-dyn3
$B/llc -mtriple=rm -O2 -filetype=obj RM-Compiler/build-linpack/linpack.ll -o $D/lp.rm.o 2>&1|head -2
$B/ld.lld -m elf64rm -e _start -o $D/linpack.rm.elf _tmp/cmpbench/start.rm.o $D/rt.rm.o $D/lp.rm.o 2>&1|head -3
echo "=== RM linpack:"
RM-Tools/sim/rmsim --elf $D/linpack.rm.elf --stats 2>&1 >/dev/null | grep -oE "steps=[0-9]+.*jumps=[0-9]+"
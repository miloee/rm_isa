#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
K=benchmarks/taclebench/upstream/bench/kernel/filterbank
BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
$CLANG $BASE -O2 -Dmain=kmain -Ibenchmarks/stubs -I$K -o $D/fb2.ll $K/filterbank.c 2>&1|head -2
$B/llc -mtriple=rm -O2 $D/fb2.ll -o - 2>/dev/null | sed -n '/^filterbank_main:/,/Lfunc_end/p' | grep -E "r18" | head -10
echo "=== 与已有 elf 的 filterbank_main 对照:"
$B/llvm-objdump -d --triple=rm --start-address=0x11e84 --stop-address=0x11ec0 $D/filterbank.elf 2>/dev/null | sed -n '5,20p'
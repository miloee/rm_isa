#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 看 filterbank_core 的末尾（探针 = 栈上 4 个 float 数组）
$B/llvm-objdump -d --triple=rm $D/filterbank.elf 2>/dev/null | sed -n '/<filterbank_core>:/,/<filterbank_init>:/p' | tail -30
#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-objdump -d --triple=rm $D/filterbank.elf 2>/dev/null | sed -n '/<filterbank_core>:/,/<filterbank_init>:/p' | head -60
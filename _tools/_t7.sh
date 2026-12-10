#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-objdump -d --no-show-raw-insn _tmp/lp-dyn3/linpack.rv.elf 2>/dev/null | sed -n '/<main>:/,/^$/p' | sed -n '10,32p'

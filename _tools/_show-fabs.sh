#!/bin/bash
cd /mnt/d/dsh_workspace
OD=/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump
echo "=== RM fabs ==="
$OD -d --no-show-raw-insn _tmp/mixobj/rm_linpack_linpack.o | sed -n '/<fabs>:/,/^$/p' | head -14
echo "=== RV fabs ==="
$OD -d --no-show-raw-insn _tmp/mixobj/rv_linpack_linpack.o | sed -n '/<fabs>:/,/^$/p' | head -14

#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== debug folds (linpack) ==="
RM_CSEL_FOLD_DEBUG=1 $B/llc -mtriple=rm -O2 RM-Compiler/build-linpack/linpack.ll -o /dev/null 2>&1 | head -6
echo "=== static ==="
python3 _tools/rm-vs-rv-static.py 2>&1 | tail -4

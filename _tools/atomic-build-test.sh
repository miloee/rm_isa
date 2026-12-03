#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
timeout 240 bash llvm-target/RM-mc/build-rm-lld.sh /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src /home/milo/rvv-alt/llvm-official/build-official 2>&1 | grep -E 'error:|done' | head -6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$CLANG" -O2 -fno-builtin -S -emit-llvm /mnt/d/dsh_workspace/_tmp/atomic/a.c -o /tmp/a.ll
"$BIN/llc" -mtriple=rm -O2 -filetype=obj /tmp/a.ll -o /tmp/a.o 2>&1 | head -3
echo llc_rc=$?

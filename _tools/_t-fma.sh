#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=asm RM-Compiler/build-linpack/linpack.ll -o /tmp/lp2.s 2>/tmp/lp2.err
echo rc=$?
echo "fmadd count: $(grep -c fmadd /tmp/lp2.s || true)"
grep -n fmadd /tmp/lp2.s | head -5
echo "--- errors:"
head -3 /tmp/lp2.err

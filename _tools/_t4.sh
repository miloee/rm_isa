#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=obj RM-Compiler/build-linpack/linpack.ll -o /tmp/rm.o
$B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj RM-Compiler/build-linpack/linpack.ll -o /tmp/rv.o
python3 _tools/_addi-cls.py

#!/bin/bash
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$BIN/llvm-mc -triple=rm -filetype=obj _tmp/rel.s -o _tmp/rel.o || exit 1
$BIN/llvm-readobj --relocations _tmp/rel.o | head -40

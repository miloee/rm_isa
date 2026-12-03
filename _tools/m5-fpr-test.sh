#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
printf 'fadd.s f1, f2, f3\naddi r1, r2, 3\nadd.s f4, f5, f6\ncsel r1, r2, r3, c4\n' | "$BIN/llvm-mc" -triple=rm -show-encoding 2>&1 | head -8

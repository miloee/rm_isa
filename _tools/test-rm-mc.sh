#!/bin/bash
cd /tmp
printf 'add r8, r9, r10\nsub r8, r9, r10\naddi r8, r9, 16\nld r8, 16(r9)\nbeq r8, r9, 16\ncsel r8, r9, r10, c1\nfadd.d f8, f9, f10\nlu12i r8, 0x12345\nret\necall\n' > rm_test.s
/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc -triple=rm -show-encoding rm_test.s 2>&1 | head -30

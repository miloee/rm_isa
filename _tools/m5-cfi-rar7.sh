#!/bin/bash
D=/home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM
ls "$D" | head -10
grep -rn 'InitMCRegisterInfo' "$D" | head -4

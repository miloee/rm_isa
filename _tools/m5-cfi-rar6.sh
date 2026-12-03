#!/bin/bash
F=/home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfo.inc
grep -n 'InitRMRegisterInfo' -A5 "$F" | head -12
grep -n 'RAReg\|RA' "$F" | head -6

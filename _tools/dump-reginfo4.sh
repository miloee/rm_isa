#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
grep -n 'RMGenRegisterInfo(' $d/RMGenRegisterInfo.inc | head -3
grep -n 'GET_REGINFO_HEADER' -A12 $d/RMGenRegisterInfo.inc | head -16

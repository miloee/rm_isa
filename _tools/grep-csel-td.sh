#!/bin/bash
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM
grep -rn "CSEL_CG\|def CSEL\|CSEL" $SRC/*.td $SRC/CodeGen/*.cpp $SRC/MCTargetDesc/*.cpp 2>/dev/null | head -40

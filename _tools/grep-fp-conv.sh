#!/bin/bash
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp
grep -n -A12 "ISD::FP_EXTEND\|ISD::FP_ROUND\|ISD::FNEG\|ISD::FABS" $SRC | head -100

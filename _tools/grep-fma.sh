#!/bin/bash
SRC=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp
grep -n -A15 "ISD::FMA\|ISD::FMULADD\|FMA" $SRC | head -60

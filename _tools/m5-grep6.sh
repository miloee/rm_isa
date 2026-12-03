#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'EmitFuncArgumentDbgValue' $S/lib/CodeGen | head -5
grep -rn 'EmitFuncArgumentDbgValue' -B4 -A12 $S/lib/CodeGen/SelectionDAG/SelectionDAGISel.cpp | head -40

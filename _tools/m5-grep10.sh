#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'LowerFormalArguments' -A 30 $S/lib/CodeGen/SelectionDAG/SelectionDAGISel.cpp | head -50

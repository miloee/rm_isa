#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'bool SelectionDAGBuilder::EmitFuncArgumentDbgValue' -A 45 $S/lib/CodeGen/SelectionDAG/SelectionDAGBuilder.cpp | head -60

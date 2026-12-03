#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/SelectionDAG/SelectionDAGDumper.cpp
grep -n 'getOperationName' -A 20 "$S" | head -30

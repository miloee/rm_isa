#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
sed -n '6309,6395p' $S/lib/CodeGen/SelectionDAG/SelectionDAGBuilder.cpp
echo '--- ArgDbgValues refs'; grep -rn 'ArgDbgValues' $S/lib/CodeGen | head -8

#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
grep -n 'CopyFromReg\|CopyToReg' lib/CodeGen/SelectionDAG/SelectionDAGISel.cpp | head -12
echo '--- default Select path ---'
grep -n 'void DAGToDAGISel::Select' -A20 lib/CodeGen/SelectionDAG/SelectionDAGISel.cpp | head -30

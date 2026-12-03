#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
sed -n '3370,3405p' lib/CodeGen/SelectionDAG/SelectionDAGISel.cpp
echo '--- around 930-960 ---'
sed -n '925,965p' lib/CodeGen/SelectionDAG/SelectionDAGISel.cpp

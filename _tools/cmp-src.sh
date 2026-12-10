#!/bin/bash
A=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp
B=/mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelLowering.cpp
echo ===Lowering===
wc -l "$A" "$B"
diff -q "$A" "$B" || diff "$A" "$B" | head -60
A2=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp
B2=/mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelDAGToDAG.cpp
echo ===DAGToDAG===
wc -l "$A2" "$B2"
diff -q "$A2" "$B2" || diff "$A2" "$B2" | head -80

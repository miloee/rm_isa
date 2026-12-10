#!/bin/bash
set -e
for F in /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelDAGToDAG.cpp; do
  python3 /mnt/d/dsh_workspace/_tools/fix-select-debug.py "$F"
done

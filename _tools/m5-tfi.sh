#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/SelectionDAG/SelectionDAG.cpp
grep -n 'SelectionDAG::getTargetFrameIndex' -A 12 "$S"
grep -n 'SelectionDAG::getFrameIndex' -A 10 "$S" | head -14

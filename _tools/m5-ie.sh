#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/SelectionDAG/InstrEmitter.cpp
grep -n 'TargetFrameIndex' "$S" | head -10
grep -n 'FrameIndexSDNode' "$S" | head -10

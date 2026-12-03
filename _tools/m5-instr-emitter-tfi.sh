#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/SelectionDAG/InstrEmitter.cpp
grep -n 'TargetFrameIndex\|CreateFI\|MO_FrameIndex\|isFrameIndex' -A3 -B3 "$S" | head -30

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target
grep -rn 'TargetFrameIndex' "$S"/*/*ISelDAGToDAG.cpp | head -10
grep -rn 'case ISD::FrameIndex' "$S"/RISCV/RISCVISelDAGToDAG.cpp "$S"/AArch64/AArch64ISelDAGToDAG.cpp | head -5
grep -rn 'SelectFrameIndex\|FrameIndexSDNode' "$S"/AArch64/AArch64ISelDAGToDAG.cpp | head -6

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/CodeGen/SelectionDAGNodes.h
grep -n 'isMachineOpcode' -A4 "$S" | head -8
grep -n 'BUILTIN_OP_END' "$S" | head -5

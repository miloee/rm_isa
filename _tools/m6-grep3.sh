#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'setlt' "$S/include/llvm/CodeGen" "$S/lib/CodeGen/SelectionDAG" 2>/dev/null | head -10

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'bool SDNode::isMachineOpcode' -A6 "$S/lib/CodeGen/SelectionDAG/" | head -10
grep -rn 'NUM_OPCODES\|GENERATED_OPCODE_END\|isMachineOpcode' "$S/include/llvm/CodeGen/SelectionDAGNodes.h" | head -10

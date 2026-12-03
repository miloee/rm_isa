#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
sed -n '520,600p' "$S/lib/CodeGen/SelectionDAG/SelectionDAGDumper.cpp"
echo '--- ops header'; grep -n 'SETLT\|SETGT\|SETLE\|SETGE\|SETNE\|SETEQ\|SETULT' "$S/include/llvm/CodeGen/ISDOpcodes.h" | head -20

#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
echo '--- RISCV target mentions'; grep -rn 'GlobalMerge' $S/llvm/lib/Target/RISCV/ | head -5
echo '--- TargetPassConfig'; grep -rn 'GlobalMerge' $S/llvm/lib/CodeGen/TargetPassConfig.cpp | head -5
echo '--- RM target machine'; grep -n 'addIRPasses\|addCodeGenPasses\|PassConfig' $S/llvm/lib/Target/RM/RMTargetMachine.cpp | head -10

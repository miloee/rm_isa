#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src
sed -n '495,525p' $S/llvm/lib/Target/RISCV/RISCVTargetMachine.cpp
echo '=== RM target machine file'; ls /mnt/d/dsh_workspace/llvm-target/RM-mc/*.cpp | head
echo '=== RM addPassesToEmitFile'; grep -n 'addPassesToEmitFile\|addIRPasses\|createPassConfig\|PassConfig' /mnt/d/dsh_workspace/llvm-target/RM-mc/RMTargetMachine.cpp | head -12

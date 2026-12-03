#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMFrameLowering.cpp
grep -n 'AddCFI\|addFrameInst\|createDefCfaRegister\|createOffset\|createRestore' "$S" | head -12
echo '--- workspace'; grep -n 'AddCFI\|addFrameInst' /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMFrameLowering.cpp | head -12

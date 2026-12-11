#!/bin/bash
cd /mnt/d/dsh_workspace
ls llvm-target/RM-mc/CodeGen/ | head -20
grep -n "RMRedundantExtensionElim" llvm-target/RM-mc/CodeGen/CMakeLists.txt 2>/dev/null
ls llvm-target/RM-mc/CMakeLists.txt 2>/dev/null && grep -n "CodeGen/" llvm-target/RM-mc/CMakeLists.txt | head -20
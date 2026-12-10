#!/bin/bash
A=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelLowering.cpp
B=/mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelLowering.cpp
echo ===WSL-source===
sed -n "262,292p" "$A"
echo ===diff===
diff -q "$A" "$B" || echo DIFFER

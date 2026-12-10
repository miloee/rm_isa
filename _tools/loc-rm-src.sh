#!/bin/bash
find /home/milo/rvv-alt -type d -name RM 2>/dev/null | head -20
echo ---
ls -d /mnt/d/dsh_workspace/llvm-target/RM-mc 2>/dev/null
echo ---
find /mnt/d/dsh_workspace -maxdepth 4 -name RMISelLowering.cpp 2>/dev/null | head -10

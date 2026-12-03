#!/bin/bash
grep -n 'RMRegisterInfo::RMRegisterInfo' -A4 /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMRegisterInfo.cpp
grep -n 'RMGenRegisterInfo(unsigned' -A4 /home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM/RMGenRegisterInfo.inc | head -8

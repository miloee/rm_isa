#!/bin/bash
grep -rn 'MCRegInfo\|InitRMMCRegisterInfo' /mnt/d/dsh_workspace/llvm-target/RM-mc/MCTargetDesc/*.cpp | head -8

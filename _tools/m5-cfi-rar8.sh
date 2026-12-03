#!/bin/bash
D=/home/milo/rvv-alt/llvm-official/build-official/lib/Target/RM
grep -rn '^static const\|RA =\|PC =' "$D/RMGenRegisterInfoTargetDesc.inc" | head -8
grep -rn 'RM::RA\|RARegister' "$D" 2>/dev/null | head -5
grep -rn 'RA' /mnt/d/dsh_workspace/llvm-target/RM-mc/RMRegisterInfo.td | head -6

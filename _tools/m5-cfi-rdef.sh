#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'R_RM_PCREL' "$S/include/llvm/BinaryFormat/ELFRelocs/RM.def" 2>/dev/null | head -8
grep -n 'M4/ELFRelocs' -A3 /mnt/d/dsh_workspace/llvm-target/RM-mc/build-rm-lld.sh | head -8

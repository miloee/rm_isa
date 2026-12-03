#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -n 'MULHU\|MULHS\|MULHSU' "$S/include/llvm/CodeGen/ISDOpcodes.h" | head -8
grep -n 'def MULH' /mnt/d/dsh_workspace/llvm-target/RM-mc/RMInstrInfo.td | head -5

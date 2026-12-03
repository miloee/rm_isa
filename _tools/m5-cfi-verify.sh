#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/MCTargetDesc/RMMCAsmInfo.cpp
grep -n 'ExceptionsType\|SupportsDebugInformation' "$S"
echo '--- asm cfi with -mattr?'; BIN=/home/milo/rvv-alt/llvm-official/build-official/bin; "$BIN/llc" -mtriple=rm -O1 /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll -o - 2>/dev/null | grep -c 'cfi'

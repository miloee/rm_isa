#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in _tmp/cmpbench/dhrystone.rm.elf _tmp/cmpbench/dhrystone.rv.elf; do
  n=$($B/llvm-objdump -d --no-show-raw-insn "$f" 2>/dev/null | grep -cE "^\s+[0-9a-f]+:")
  b=$($B/llvm-objdump -d --no-show-raw-insn "$f" 2>/dev/null | grep -cE "^\s+[0-9a-f]+:\s+(beq|bne|blt|bge|bltu|bgeu|bt|c\.beqz|c\.bnez)")
  echo "$f static=$n condbr=$b"
done

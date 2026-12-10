#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in _tmp/cmpbench/dhrystone.rm.elf _tmp/cmpbench/dhrystone.rv.elf; do
  out=$($B/llvm-objdump -d --no-show-raw-insn "$f" 2>/dev/null)
  n=$(echo "$out" | grep -cE "^[[:space:]]*[0-9a-f]+:")
  b=$(echo "$out" | grep -cE "^[[:space:]]*[0-9a-f]+:[[:space:]]+(beq|bne|blt|bge|bltu|bgeu|bt|c\.beqz|c\.bnez|beqz|bnez|blez|bgez|bltz|bgtz)")
  j=$(echo "$out" | grep -cE "^[[:space:]]*[0-9a-f]+:[[:space:]]+(jal|jalr|j|ret|call|c\.j|c\.jr|c\.jalr)")
  echo "$(basename $f): static=$n condbr=$b jumps=$j"
done

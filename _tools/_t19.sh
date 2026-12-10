#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p _tmp/brtest
cat > _tmp/brtest/t.s <<'EOF'
.text
.globl _start
_start:
  li r1, 100
loop:
  addi r1, r1, -1
  bne r1, r63, loop
  li r28, 93
  ecall
EOF
$B/llvm-mc -triple=rm -filetype=obj _tmp/brtest/t.s -o _tmp/brtest/t.o && $B/ld.lld -m elf64rm -e _start -o _tmp/brtest/t.elf _tmp/brtest/t.o && echo linked
RM-Tools/sim/rmsim --elf _tmp/brtest/t.elf --stats 2>&1 >/dev/null | grep -o "steps=[0-9]*.*jumps=[0-9]*"

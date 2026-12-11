#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p _tmp/idx
cat > _tmp/idx/t.s <<'EOF'
.text
.globl _start
_start:
  li sp, 0x80000
  auipc r10, buf
  addi r10, r10, 0
  li r1, 0
  li r2, 100
  li r3, 7
loop:
  swx r3, r10, r1
  addi r1, r1, 4
  bne r1, r2, loop
  lw r21, 16(r10)
  li r28, 93
  ecall
.data
.align 4
buf: .space 128
EOF
$B/llvm-mc -triple=rm -filetype=obj _tmp/idx/t.s -o _tmp/idx/t.o 2>&1|head -3
$B/ld.lld -m elf64rm -e _start -o _tmp/idx/t.elf _tmp/idx/t.o 2>&1|head -3
echo -n "rmsim swx test: "; timeout 30 RM-Tools/sim/rmsim --elf _tmp/idx/t.elf --syscall 2>&1|head -3; echo "rc=$?"
echo -n "spike-rm:"; timeout 30 _tools/spike-rm/riscv-isa-sim/build/rm-spike _tmp/idx/t.elf 2>&1|head -3; echo "rc=$?"
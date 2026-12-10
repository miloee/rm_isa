#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
cat > /tmp/idx.s <<'EOF'
.text
.globl _start
_start:
  li r1, 0x10000
  li r2, 8
  li r3, 0x1234
  sdx r3, r1, r2
  ldx r4, r1, r2
  li r21, 0
  beq r4, r3, done
  li r21, 1
done:
  li r28, 93
  ecall
EOF
$B/llvm-mc -triple=rm -filetype=obj /tmp/idx.s -o /tmp/idx.o && $B/ld.lld -m elf64rm -e _start -o /tmp/idx.elf /tmp/idx.o && echo LINKED
$B/llvm-objdump -d --no-show-raw-insn /tmp/idx.elf | head -14
echo "--- rmsim:"
RM-Tools/sim/rmsim --elf /tmp/idx.elf --dump-regs 2>&1 | tail -2
echo "rc=$?"
echo "--- spike-rm:"
/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike --isa=RV64IMC_Zicsr /tmp/idx.elf 2>&1 | tail -2; echo rc=$?

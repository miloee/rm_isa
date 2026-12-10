#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "=== coremark (works): fsdsp/ldsp count"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/coremark.rv.elf 2>/dev/null | grep -c "c.fsdsp"
echo "=== linpack rv: fsdsp count"
$B/llvm-objdump -d --no-show-raw-insn _tmp/lp-dyn3/linpack.rv.elf 2>/dev/null | grep -c "c.fsdsp"
echo "=== tiny test"
cat > /tmp/cf.s <<'EOF'
.text
.globl _start
_start:
  c.fsdsp fs0, 16(sp)
  li a0, 0
1: j 1b
EOF
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj /tmp/cf.s -o /tmp/cf.o 2>&1 | head -3
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o /tmp/cf.elf /tmp/cf.o 2>&1 | head -3
timeout 5 /home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike --isa=rv64gc -l /tmp/cf.elf 2>&1 | head -6

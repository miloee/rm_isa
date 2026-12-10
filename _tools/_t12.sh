#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
cat > /tmp/fpt.s <<'EOF'
.text
.globl main
main:
  fmv.d.x fa0, zero
  addi sp, sp, -16
  fsd fa0, 8(sp)
  fld fa1, 8(sp)
  addi sp, sp, 16
  li a0, 0
  ret
EOF
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj /tmp/fpt.s -o /tmp/fpt.o || exit 1
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj _tools/rvbench/start.s -o /tmp/st.o || exit 1
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o /tmp/fpt.elf /tmp/st.o /tmp/fpt.o || exit 1
timeout 10 $S --isa=rv64gc /tmp/fpt.elf >/dev/null 2>&1; echo "rv64gc rc=$?"
timeout 10 $S --isa=rv64imafdc /tmp/fpt.elf >/dev/null 2>&1; echo "rv64imafdc rc=$?"

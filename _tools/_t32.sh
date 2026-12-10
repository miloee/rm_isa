#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
mkdir -p _tmp/jtest
cat > _tmp/jtest/j.s <<'EOF'
.text
.globl main
main:
  li s0, 100
loop:
  call f
  addi s0, s0, -1
  bnez s0, loop
  li a0, 0
  ret
f:
  ret
EOF
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj _tmp/jtest/j.s -o _tmp/jtest/j.o || exit 1
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj _tools/rvbench/start.s -o _tmp/jtest/st.o || exit 1
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o _tmp/jtest/j.elf _tmp/jtest/st.o _tmp/jtest/j.o || exit 1
th=$($B/llvm-readobj --symbols _tmp/jtest/j.elf | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
timeout 30 $S --isa=rv64gc --log-commits --log=_tmp/jtest/j.log _tmp/jtest/j.elf >/dev/null 2>&1
python3 _tools/rv-log-count.py "--tohost=$th" _tmp/jtest/j.log
echo "(期望 jumps ≈ 300：100 次 call(auipc+jalr) + 100 次 ret + 100 次 loop 分支是 condbr)"

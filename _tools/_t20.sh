#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
mkdir -p _tmp/brtest
cat > _tmp/brtest/rv.s <<'EOF'
.text
.globl main
main:
  li a0, 0
  li t0, 100
loop:
  addi t0, t0, -1
  bne t0, zero, loop
  ret
EOF
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj _tmp/brtest/rv.s -o _tmp/brtest/rv.o || exit 1
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj _tools/rvbench/start.s -o _tmp/brtest/st.o || exit 1
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o _tmp/brtest/rv.elf _tmp/brtest/st.o _tmp/brtest/rv.o || exit 1
th=$($B/llvm-readobj --symbols _tmp/brtest/rv.elf | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
timeout 30 $S --isa=rv64gc --log-commits --log=_tmp/brtest/rv.log _tmp/brtest/rv.elf >/dev/null 2>&1
echo "spike rc=$?"
python3 _tools/rv-log-count.py "--tohost=$th" _tmp/brtest/rv.log

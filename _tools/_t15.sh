#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
D=_tmp/lp-dyn3
B=/home/milo/rvv-alt/llvm-official/build-official/bin
S=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
cat > "$D/start-fs.s" <<'EOF'
    .section .text.start,"ax",@progbits
    .globl _start
_start:
    li sp, 0x80100000
    li t0, 0x6000        # mstatus.FS = Dirty（否则 FP 指令被判非法）
    csrs mstatus, t0
    call main
    slli a0, a0, 1
    ori  a0, a0, 1
    la   t0, tohost
    sd   a0, 0(t0)
1:  j 1b
    .data
    .align 3
    .globl tohost
tohost: .dword 0
    .align 3
    .globl fromhost
fromhost: .dword 0
EOF
$B/llvm-mc -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj "$D/start-fs.s" -o "$D/start-fs.o" || exit 1
$B/ld.lld -m elf64lriscv -T _tools/rvbench/rv.ld -o "$D/linpack.fs.elf" "$D/start-fs.o" "$D/rt.rv.o" "$D/lp.rv.o" || exit 1
timeout 120 $S --isa=rv64gc "$D/linpack.fs.elf" >/dev/null 2>&1; echo "spike(FS enabled) rc=$?"

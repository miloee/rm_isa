#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
RVSPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
echo "=== rv64 lms spike with stderr:"
timeout 60 $RVSPIKE --isa=rv64gc $D/lms.rv.elf 2>&1 | head -8; echo "rc=$?"
echo "=== rv64 md5 对照:"
$RVSPIKE --isa=rv64gc $D/matrix1.rv.elf 2>&1 | head -5
#!/bin/bash
cd /mnt/d/dsh_workspace
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$BIN/llvm-readelf --file-header --program-headers _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | head -25
echo '--- run'; timeout 30 $SPIKE --isa=rv64gc _tmp/cmpbench/dhrystone.rv.elf >/dev/null 2>/tmp/rvdbg.err; echo rc=$?; head -3 /tmp/rvdbg.err

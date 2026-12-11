#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/scimark2-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
STUBS=benchmarks/stubs
cat > _tmp/sintest/t.c <<'EOF'
#include <stdio.h>
double sin(double);
unsigned long bits(double d){union{double d;unsigned long u;}v;v.d=d;return v.u;}
int kmain(void){
  double xs[] = {0.1, 0.39269908169872414, 0.7853981633974483, 1.2, 3.14159, -0.7};
  int i;
  for (i=0;i<6;i++) printf("%016lx\n", bits(sin(xs[i])));
  return 0;
}
EOF
$CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -ffp-contract=off -I$STUBS -O2 -S -emit-llvm -o _tmp/sintest/t.ll _tmp/sintest/t.c 2>&1|head -2
$CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -ffp-contract=off -I$STUBS -O2 -S -emit-llvm -o _tmp/sintest/m.ll benchmarks/scimark2/port_rm/rm_math.c 2>&1|head -2
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/sintest/t.ll -o _tmp/sintest/t.o 2>&1|head -2
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/sintest/m.ll -o _tmp/sintest/m.o 2>&1|head -2
$B/ld.lld -m elf64rm -e _start -o _tmp/sintest/t.elf $D/start.o $D/sys.o $D/rt.o _tmp/sintest/t.o _tmp/sintest/m.o 2>&1|head -3
echo "=== RM sin:"
timeout 30 RM-Tools/sim/rmsim --elf _tmp/sintest/t.elf --syscall 2>&1|head -8
echo "=== native sin:"
gcc -O2 -w -ffp-contract=off -ffreestanding -isystem $STUBS -Dmain=kmain -I. _tmp/sintest/t.c benchmarks/scimark2/port_rm/rm_math.c benchmarks/scimark2/port_rm/native_io.c _tools/m5-bench-runtime.c -o _tmp/sintest/t.native 2>&1|head -3
_tmp/sintest/t.native 2>&1|head -8
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
D=_tmp/scimark2-llc
STUBS=benchmarks/stubs
mkdir -p _tmp/seltest
cat > _tmp/seltest/t.c <<'EOF'
#include <stdio.h>
unsigned long bits(double d){union{double d;unsigned long u;}v;v.d=d;return v.u;}
int main(void){
  double vals[] = {0.1, -0.7, 3.14159, -3.14159, 1e-9, -1e-9};
  int i;
  for (i=0;i<6;i++) {
    double x = vals[i];
    double a = x < 0.0 ? -x : x;
    double s = x < 0.0 ? -1.25 : 0.75;
    double t = a > 1.5 ? 100.0 - a : a;
    printf("%016lx %016lx %016lx\n", bits(a), bits(s), bits(t));
  }
  return 0;
}
EOF
$CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -ffp-contract=off -I$STUBS -O2 -S -emit-llvm -o _tmp/seltest/t.ll _tmp/seltest/t.c 2>&1|head -2
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/seltest/t.ll -o _tmp/seltest/t.o 2>&1|head -2
$B/ld.lld -m elf64rm -e _start -o _tmp/seltest/t.elf $D/start.o $D/sys.o $D/rt.o _tmp/seltest/t.o 2>&1|head -3
echo "=== RM:"; timeout 30 RM-Tools/sim/rmsim --elf _tmp/seltest/t.elf --syscall 2>&1|head -8
echo "=== native:"; gcc -O2 -w -ffp-contract=off -ffreestanding -isystem $STUBS -I. _tmp/seltest/t.c benchmarks/scimark2/port_rm/native_io.c _tools/m5-bench-runtime.c -o _tmp/seltest/t.native 2>&1|head -3
_tmp/seltest/t.native 2>&1|head -8
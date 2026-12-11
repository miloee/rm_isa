#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
mkdir -p _tmp/stk
cat > _tmp/stk/t.c <<'EOF'
volatile int sink;
void callee(float *a, float *b, float *c, float *d) { a[0]=1;b[0]=2;c[0]=3;d[0]=4; }
int kmain(void) {
  float r[256], y[256], H[8][32], F[8][32];
  int i;
  for (i=0;i<256;i++) { r[i]=i; y[i]=0; }
  for (i=0;i<8;i++) { H[i][0]=i; F[i][0]=i; }
  callee(r,y,&H[0][0],&F[0][0]);
  sink = (int)y[0];
  return (int)(r[0]+y[0]+H[0][0]+F[0][0]);
}
EOF
$CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -O2 -S -emit-llvm -o _tmp/stk/t.ll _tmp/stk/t.c 2>&1|head -2
$B/llc -mtriple=rm -O2 _tmp/stk/t.ll -o - 2>&1 | sed -n '/^kmain:/,/Lfunc_end/p' | head -30
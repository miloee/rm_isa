#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p _tmp/ldx
cat > _tmp/ldx/t.c <<'EOF'
int a[8];
int b[8];
int kmain(void) {
  int i;
  for (i=0;i<8;i++) a[i]=i*10;
  for (i=0;i<8;i++) b[i]=a[7-i];
  int s=0;
  for (i=0;i<8;i++) s+=b[i];
  return s;   /* 70+60+..+0 = 280 */
}
EOF
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
$CLANG --target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -O2 -S -emit-llvm -o _tmp/ldx/t.ll _tmp/ldx/t.c 2>&1|head -2
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/ldx/t.ll -o _tmp/ldx/t.o 2>&1|head -2
$B/llc -mtriple=rm -O2 _tmp/ldx/t.ll -o _tmp/ldx/t.s 2>&1|head -2
echo "=== RM asm:"; sed -n '/kmain:/,/Lfunc_end/p' _tmp/ldx/t.s | head -40
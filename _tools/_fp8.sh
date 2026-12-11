#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
# store 侧：把 double 存进 float 数组
cat > $D/ts.ll <<'EOF'
@fa = global [2 x float] zeroinitializer
define void @st(double %d) {
  %f = fptrunc double %d to float
  store float %f, ptr @fa, align 4
  ret void
}
EOF
echo "=== RM trunc store:"; $B/llc -mtriple=rm -O2 $D/ts.ll -o - 2>&1 | grep -E "sw|fcvt|fsgnj|lu12i|addi"
echo "=== RV64 trunc store:"; $B/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 $D/ts.ll -o - 2>&1 | grep -E "fsw|fcvt"
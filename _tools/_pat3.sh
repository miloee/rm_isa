#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# 测 kmain 第二半的关键结构：i1 phi + i64 phi + 大 switch/if 树
cat > $D/pat3.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pat3(i64 %k0, float %r0) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %k = phi i64 [ %k0, %entry ], [ %k2, %cont ]
  %r = phi float [ %r0, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %i = trunc i64 %k to i32
  %f = uitofp nneg i32 %i to float
  %m = fmul nnan float %f, 1.000000e+00
  %e = fpext float %m to double
  %c = fcmp ogt double %e, 6.000000e+00
  br i1 %c, label %a, label %b
a:
  %neg = fneg float %m
  %sel = select i1 %flag, float %neg, float %m
  br label %cont
b:
  %sel2 = select i1 %flag, float %m, float %m
  br label %cont
cont:
  %r2 = phi float [ %sel, %a ], [ %sel2, %b ]
  %flag2 = xor i1 %flag, true
  %k2 = add nuw nsw i64 %k, 1
  %done = icmp eq i64 %k2, 10
  br i1 %done, label %exit, label %loop
exit:
  ret float %r2
}
EOF
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/pat3.ll -o /dev/null >/dev/null 2>&1
  echo "pat3 $o rc=$?"
done
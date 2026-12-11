#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
cat > $D/pat2.ll <<'EOF'
declare float @llvm.fmuladd.f32(float, float, float)
define i32 @pat2(float %x0, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %v = phi float [ %x0, %entry ], [ %v2, %cont ]
  %neg = fneg float %v
  %fma = tail call float @llvm.fmuladd.f32(float %neg, float %v, float 2.000000e+00)
  %e1 = fpext float %fma to double
  %e2 = fpext float %v to double
  %m = fmul double %e2, 2.000000e+00
  %d = fdiv double %e1, %m
  %t = fptrunc double %d to float
  %add = fadd float %v, %t
  %cmp = fcmp olt float %add, 0.000000e+00
  %neg2 = fneg float %add
  %sel = select i1 %cmp, float %neg2, float %add
  %e3 = fpext float %sel to double
  %cmp2 = fcmp ugt double %e3, 1.000000e-05
  br i1 %cmp2, label %cont, label %cont
cont:
  %v2 = phi float [ %add, %loop ]
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
EOF
for o in O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/pat2.ll -o /dev/null >/dev/null 2>&1
  echo "pat2 $o rc=$?"
done
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# A: 去掉 select（两分支都直接传 m）
cat > $D/pA.ll <<'EOF'
define float @pA(i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %f = uitofp nneg i32 %i to float
  %e = fpext float %f to double
  %c = fcmp ogt double %e, 6.000000e+00
  br i1 %c, label %a, label %b
a: br label %cont
b: br label %cont
cont:
  %r2 = phi float [ %f, %a ], [ %f, %b ]
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pA.ll -o /dev/null >/dev/null 2>&1; echo "pA $o rc=$?"; done
# B: 去掉 uitofp，用参数
cat > $D/pB.ll <<'EOF'
define float @pB(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ %x, %entry ], [ %r2, %cont ]
  %e = fpext float %r to double
  %c = fcmp ogt double %e, 6.000000e+00
  br i1 %c, label %a, label %b
a: br label %cont
b: br label %cont
cont:
  %r2 = phi float [ %r, %a ], [ %r, %b ]
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pB.ll -o /dev/null >/dev/null 2>&1; echo "pB $o rc=$?"; done
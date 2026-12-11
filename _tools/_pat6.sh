#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# E: 有 i1 phi、无 select（直接 br）
cat > $D/pE.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pE(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %e = fpext float %r to double
  %c = fcmp ogt double %e, 6.000000e+00
  br i1 %c, label %a, label %b
a: br label %cont
b: br label %cont
cont:
  %r2 = phi float [ %r, %a ], [ %r, %b ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pE.ll -o /dev/null >/dev/null 2>&1; echo "pE(no select) $o rc=$?"; done
# F: 只有 select 有 i1 phi 条件，无 fpext/fcmp
cat > $D/pF.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pF(float %x, i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ %x, %entry ], [ %sel, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %neg = fneg float %r
  %sel = select i1 %flag, float %neg, float %r
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %sel
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pF.ll -o /dev/null >/dev/null 2>&1; echo "pF(sel only) $o rc=$?"; done
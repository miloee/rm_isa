#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# pC 但去掉 fpext/fcmp 分支，改成无条件进入 a 块
cat > $D/pK.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pK(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %neg = fneg float %r
  %sel = select i1 %flag, float %neg, float %r
  %neg2 = fneg float %sel
  %sel2 = select i1 %flag, float %neg2, float %sel
  %r2 = fadd float %sel, %sel2
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pK.ll -o /dev/null >/dev/null 2>&1; echo "pK(two selects) $o rc=$?"; done
# pL: pK 去掉第二个 select
cat > $D/pL.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pL(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %neg = fneg float %r
  %sel = select i1 %flag, float %neg, float %r
  %r2 = fadd float %sel, 1.000000e+00
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pL.ll -o /dev/null >/dev/null 2>&1; echo "pL(one select) $o rc=$?"; done
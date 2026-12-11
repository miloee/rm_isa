#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
# c5: 只有 a 块（无 b）
cat > $D/c5.ll <<'EOF'
@g = internal global i1 false, align 4
define float @c5(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %neg = fneg float %r
  %sel = select i1 %flag, float %neg, float %r
  br label %cont
cont:
  %r2 = phi float [ %sel, %loop ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
run c5
# c6: c1 但两个块都可到达（a->cont, b->cont，branch 到 a/b）
cat > $D/c6.ll <<'EOF'
@g = internal global i1 false, align 4
define float @c6(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  br i1 %flag, label %a, label %b
a:
  %neg = fneg float %r
  %sel = select i1 %flag, float %neg, float %r
  br label %cont
b:
  %sel2 = select i1 %flag, float %r, float %r
  br label %cont
cont:
  %r2 = phi float [ %sel, %a ], [ %sel2, %b ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
run c6
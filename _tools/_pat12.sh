#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
# c3: c1 但 select 返回 i64（整数）
cat > $D/c3.ll <<'EOF'
@g = internal global i1 false, align 4
define i64 @c3(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi i64 [ 1, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  br label %a
a:
  %neg = sub i64 0, %r
  %sel = select i1 %flag, i64 %neg, i64 %r
  br label %cont
b:
  %sel2 = select i1 %flag, i64 %r, i64 %r
  br label %cont
cont:
  %r2 = phi i64 [ %sel, %a ], [ %sel2, %b ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret i64 %r2
}
EOF
run c3
# c4: c1 但 select 返回 double
cat > $D/c4.ll <<'EOF'
@g = internal global i1 false, align 4
define double @c4(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi double [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  br label %a
a:
  %neg = fneg double %r
  %sel = select i1 %flag, double %neg, double %r
  br label %cont
b:
  %sel2 = select i1 %flag, double %r, double %r
  br label %cont
cont:
  %r2 = phi double [ %sel, %a ], [ %sel2, %b ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret double %r2
}
EOF
run c4
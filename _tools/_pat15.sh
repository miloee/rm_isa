#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
# c11: @g = true
sed 's/global i1 false/global i1 true/' $D/c5.ll > $D/c11.ll
run c11
# c12: @g 外部声明（不折叠）
cat > $D/c12.ll <<'EOF'
@g = external global i1
define float @c12(i32 %n) {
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
run c12
# c13: 用 i8 load 转 i1（避免 i1 load）
cat > $D/c13.ll <<'EOF'
@g = internal global i8 0, align 4
define float @c13(i32 %n) {
entry:
  %gv8 = load i8, ptr @g, align 4
  %gv = trunc i8 %gv8 to i1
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
run c13
#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
mk(){ cat > "$D/$1.ll"; }
run(){ for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o rc=$? "; done; echo; }
# C1: pC 但 br 无条件进 a（去掉 fpext/fcmp）
cat > $D/c1.ll <<'EOF'
@g = internal global i1 false, align 4
define float @c1(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  br label %a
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
run c1
# C2: pC 保留 fcmp 分支但两个 select 都用常量 1
cat > $D/c2.ll <<'EOF'
@g = internal global i1 false, align 4
define float @c2(i32 %n) {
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
a:
  br label %cont
b:
  br label %cont
cont:
  %r2 = phi float [ %r, %a ], [ %r, %b ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
run c2
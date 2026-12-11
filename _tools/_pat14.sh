#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
# c7: c5 但 cond 是 icmp（非 phi）
cat > $D/c7.ll <<'EOF'
define float @c7(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ %x, %entry ], [ %r2, %cont ]
  %neg = fneg float %r
  %cond = fcmp olt float %r, 0.000000e+00
  %sel = select i1 %cond, float %neg, float %r
  br label %cont
cont:
  %r2 = phi float [ %sel, %loop ]
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
run c7
# c8: c5 但 phi 是 i32（cond 用 icmp 得到）
cat > $D/c8.ll <<'EOF'
define float @c8(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ %x, %entry ], [ %r2, %cont ]
  %f = phi i32 [ 1, %entry ], [ %f2, %cont ]
  %cond = icmp ne i32 %f, 0
  %neg = fneg float %r
  %sel = select i1 %cond, float %neg, float %r
  br label %cont
cont:
  %r2 = phi float [ %sel, %loop ]
  %f2 = phi i32 [ 0, %loop ]
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
run c8
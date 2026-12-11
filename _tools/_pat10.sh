#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# 有效 IR：i1 phi + select（cond 用 phi）
cat > $D/pM.ll <<'EOF'
define float @pM(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %loop ]
  %r = phi float [ %x, %entry ], [ %r2, %loop ]
  %flag = phi i1 [ true, %entry ], [ %flag2, %loop ]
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
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pM.ll -o /dev/null >/dev/null 2>&1; echo "pM(phi i1 cond) $o rc=$?"; done
# 对照：cond 用 icmp（不是 phi）
cat > $D/pN.ll <<'EOF'
define float @pN(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %loop ]
  %r = phi float [ %x, %entry ], [ %r2, %loop ]
  %cmp = fcmp olt float %r, 0.000000e+00
  %neg = fneg float %r
  %sel = select i1 %cmp, float %neg, float %r
  %r2 = fadd float %sel, 1.000000e+00
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pN.ll -o /dev/null >/dev/null 2>&1; echo "pN(icmp cond) $o rc=$?"; done
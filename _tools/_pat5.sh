#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# C: 加回 select + i1 phi（关键差异）
cat > $D/pC.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pC(i32 %n) {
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
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pC.ll -o /dev/null >/dev/null 2>&1; echo "pC $o rc=$?"; done
# D: pC 去掉 i1 phi/load
sed '/%flag = phi/d; /%flag2 = xor/d; s/%gv = load i1, ptr @g, align 4//; s/select i1 %flag/select i1 true/g' $D/pC.ll > $D/pD.ll
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pD.ll -o /dev/null >/dev/null 2>&1; echo "pD $o rc=$?"; done
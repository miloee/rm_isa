#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
echo -n "pC default: "; $B/llc -mtriple=rm -O1 -filetype=obj $D/pC.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
echo -n "pC no-cselfold: "; RM_NO_CSELFOLD=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/pC.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
# G: pC 变体，去掉 xor（flag 不变）
sed 's/%flag2 = xor i1 %flag, true/%flag2 = phi i1 [ %gv, %cont ]/' $D/pC.ll > $D/pG.ll
echo -n "pG (no xor): "; $B/llc -mtriple=rm -O1 -filetype=obj $D/pG.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
# H: pC 变体，两个 select 都用同一个 flag（无 phi）
cat > $D/pH.ll <<'EOF'
@g = internal global i1 false, align 4
define float @pH(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %neg = fneg float %r
  %sel = select i1 %gv, float %neg, float %r
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont: br label %loop
exit: ret float %sel
}
EOF
echo -n "pH (no i1 phi): "; $B/llc -mtriple=rm -O1 -filetype=obj $D/pH.ll -o /dev/null >/dev/null 2>&1; echo rc=$?